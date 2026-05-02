#include "InstrumentDataModel.h"
#include "MessageService.h"
#include "Functions.h"
#include "OptionPricingUtilities.h"
#include "VolatilityManagerModel.h"
#include "DataTypes.h"
#include "TradingTimeManager.h"
#include "AbnormalNoticeDataModel.h"

#include <QTextStream>
#include <QMessageBox>
#include <QCoreApplication>
#include <QAbstractButton>
#include <QTimer>
#include <QDebug>
#include <QFile>
#include <QSettings>
#include <QRegularExpression>
#include <QtGlobal>
#include <cmath>
#include <sstream>
#include <QDir>
#include <QtConcurrent/QtConcurrent>
#include <windows.h>
#include <QApplication>

using namespace std;
using namespace Qt;

const QMap<InstrumentColumnHeader, QString> InstrumentDataModel::columnHeaderText
{
	{ InstrumentColumnHeader::BID_SIDE_ALLOWED, "QT#Max_b" },
	{ InstrumentColumnHeader::BID_SIDE_TRADED, "QT#b" },
	{ InstrumentColumnHeader::BID_TRADING_FLAG, "m(bid)" },
	{ InstrumentColumnHeader::BID_STATUS, "Status(bid)" },
	{ InstrumentColumnHeader::BID_SIDE_AUTO_CLEAR_ALLOWED, "AC#Max_b" },
	{ InstrumentColumnHeader::ASK_SIDE_AUTO_CLEAR_ALLOWED, "AC#Max_a" },
	{ InstrumentColumnHeader::OWN_BID_VOLUME1, "Own b#" },
	{ InstrumentColumnHeader::OWN_BID_PRICE1, "Own b" },
	{ InstrumentColumnHeader::MARKET_BID_VOLUME, "Bid#" },
	{ InstrumentColumnHeader::MARKET_BID_PRICE, "Bid" },
	{ InstrumentColumnHeader::INSTRUMENT_ID, "FeedCode" },
	{ InstrumentColumnHeader::MARKET_ASK_PRICE, "Ask" },
	{ InstrumentColumnHeader::MARKET_ASK_VOLUME, "Ask#" },

	{ InstrumentColumnHeader::MARKET_BID_PRICE2, "Bid2" },
	{ InstrumentColumnHeader::MARKET_BID_VOLUME2, "Bid2#" },
	{ InstrumentColumnHeader::MARKET_ASK_PRICE2, "Ask2" },
	{ InstrumentColumnHeader::MARKET_ASK_VOLUME2, "Ask2#" },

	{ InstrumentColumnHeader::MARKET_BID_PRICE3, "Bid3" },
	{ InstrumentColumnHeader::MARKET_BID_VOLUME3, "Bid3#" },
	{ InstrumentColumnHeader::MARKET_ASK_PRICE3, "Ask3" },
	{ InstrumentColumnHeader::MARKET_ASK_VOLUME3, "Ask3#" },

	{ InstrumentColumnHeader::MARKET_BID_PRICE4, "Bid4" },
	{ InstrumentColumnHeader::MARKET_BID_VOLUME4, "Bid4#" },
	{ InstrumentColumnHeader::MARKET_ASK_PRICE4, "Ask4" },
	{ InstrumentColumnHeader::MARKET_ASK_VOLUME4, "Ask4#" },

	{ InstrumentColumnHeader::MARKET_BID_PRICE5, "Bid5" },
	{ InstrumentColumnHeader::MARKET_BID_VOLUME5, "Bid5#" },
	{ InstrumentColumnHeader::MARKET_ASK_PRICE5, "Ask5" },
	{ InstrumentColumnHeader::MARKET_ASK_VOLUME5, "Ask5#" },

	{ InstrumentColumnHeader::OWN_ASK_PRICE1, "Own a" },
	{ InstrumentColumnHeader::OWN_ASK_VOLUME1, "Own a#" },
	{ InstrumentColumnHeader::ASK_STATUS, "Status(ask)" },
	{ InstrumentColumnHeader::ASK_TRADING_FLAG, "m(ask)" },
	{ InstrumentColumnHeader::ASK_SIDE_TRADED, "QT#a" },
	{ InstrumentColumnHeader::ASK_SIDE_ALLOWED,"QT#Max_a" },
	{ InstrumentColumnHeader::BID_ORDER_ID,"OrderID(bid)" },
	{ InstrumentColumnHeader::ASK_ORDER_ID,"OrderID(ask)" },
	{ InstrumentColumnHeader::LONG_POSITION, "L.Pos" },
	{ InstrumentColumnHeader::SHORT_POSITION, "S.Pos" },
	{ InstrumentColumnHeader::UNDERLYING_ID, "underlying" },
	{ InstrumentColumnHeader::STRIKE, "Strike" },
	{ InstrumentColumnHeader::EXPIRY_DATE, "expiry" },
	{ InstrumentColumnHeader::CALL_PUT, "type" },
	{ InstrumentColumnHeader::MAX_RETIRES,"retry(max)" },
	{ InstrumentColumnHeader::RETIRES,"retry" },
	{ InstrumentColumnHeader::ERROR_ID, "ErrorID" },
	{ InstrumentColumnHeader::LOTS, "Lots" },
	{ InstrumentColumnHeader::UPDATE_TIME, "Time" },
	{ InstrumentColumnHeader::MULTIPLIER, "Multiplier" },
	{ InstrumentColumnHeader::EXCHANGE_ID, "Exchange" },
	{ InstrumentColumnHeader::PAIR_INDEX, "PairIndex" },
	{ InstrumentColumnHeader::THEORETICAL_VOLATILITY, "Theo.Vol." },
	{ InstrumentColumnHeader::THEORETICAL_PRICE, "Theo" },
	{ InstrumentColumnHeader::BASE_OFFSET, "Base Offset" },
	{ InstrumentColumnHeader::VOL_OFFSET, "Vol Offset" },
	{ InstrumentColumnHeader::VOLATILITY_ADJUSTMENT, "Vol. Adjust." },
	{ InstrumentColumnHeader::CURVE_ID, "Curve ID" },
	{ InstrumentColumnHeader::THETA, "theta" },
	{ InstrumentColumnHeader::VEGA, "vega" },
	{ InstrumentColumnHeader::DELTA, "delta" },
	{ InstrumentColumnHeader::GAMMA, "gamma" },
	{ InstrumentColumnHeader::SENSITIVITY, "sensitivity" },
	{ InstrumentColumnHeader::VOLATILITY_BID_SPREAD, "volBid" },
	{ InstrumentColumnHeader::VOLATILITY_ASK_SPREAD, "volAsk" },
	{ InstrumentColumnHeader::BASEBIDSPREAD, "BoBid" },
	{ InstrumentColumnHeader::BASEASKSPREAD, "BoAsk" },
	{ InstrumentColumnHeader::BIDOFFSET, "oBid" },
	{ InstrumentColumnHeader::ASKOFFSET, "oAsk" },
	{ InstrumentColumnHeader::BASE_INSTRUMENT_ID, "Base InstrumentID" },
	{ InstrumentColumnHeader::BEST_BID, "BestBid" },
	{ InstrumentColumnHeader::BEST_ASK, "BestAsk" },
	{ InstrumentColumnHeader::OFFSET_ADJUSTMENT, "Offset Adjust." },
	{ InstrumentColumnHeader::OPTION_PRICING_MODEL, "Pricing Model" },
	{ InstrumentColumnHeader::IS_CONTINUOUS_BIDDING, "Is Continuous Quoting" },
	{ InstrumentColumnHeader::YIELDCURVE_ID, "Yield CurveID" },
	{ InstrumentColumnHeader::UPPER_LIMIT, "Upper Limit" },
	{ InstrumentColumnHeader::LOWER_LIMIT, "Lower Limit" },
	{ InstrumentColumnHeader::MARKET_VOLUME, "Market Volume" },
	{ InstrumentColumnHeader::MARKET_TURNOVER, "Market Turnover" },
	{ InstrumentColumnHeader::BASE_INSTRUMENT_MULTIPLIER, "Base Multiplier" },
	{ InstrumentColumnHeader::INSTRUMENT_TYPE, "Type" },
	{ InstrumentColumnHeader::CONSOLIDATOR_TYPE, "Consolidator" },
	{ InstrumentColumnHeader::CHILD_INSTRUMENT_IDS, "Child Instrument Ids" },
	{ InstrumentColumnHeader::TRADING_STATUS, "T. Status" },
	{ InstrumentColumnHeader::MIN_VOLUME, "Min Volume" },
	{ InstrumentColumnHeader::IS_RESPONDING, "Is Responding" },
	{ InstrumentColumnHeader::OBLIGATED_RESPONSE_SEC, "Obligated Response Sec" },
	{ InstrumentColumnHeader::MAX_RESPONSE_DELAY_SEC, "Max Response Delay Sec" },
	{ InstrumentColumnHeader::TOTAL_CANCEL_COUNT, "Cancel Count" },
	{ InstrumentColumnHeader::MAX_TOTAL_CANCEL_COUNT, "Max Cancel Count" },
	{ InstrumentColumnHeader::THEORETICAL_BID_PRICE, "Theo.BidP" },
	{ InstrumentColumnHeader::THEORETICAL_ASK_PRICE, "Theo.AskP" },
	{ InstrumentColumnHeader::PANIC_MODE_MULTIPLIER, "Panic Mul." },
	{ InstrumentColumnHeader::BID_SIDE_TRADED_TO_CLEAR, "AC#b" },
	{ InstrumentColumnHeader::ASK_SIDE_TRADED_TO_CLEAR, "AC#a" },
	{ InstrumentColumnHeader::PRE_SETTLE_PRICE, "PreSettleP." },
	{ InstrumentColumnHeader::SPREAD_MANUAL_MULTIPLIER, "Spread Manual Mul." },
	{ InstrumentColumnHeader::LAST_PRICE_ON_MARKET, "Last Price" },
	{ InstrumentColumnHeader::TARGET_POSITION, "Target Position" }, 
	{ InstrumentColumnHeader::BID_FADER, "Bid Fader" },
	{ InstrumentColumnHeader::ASK_FADER, "Ask Fader" },
	{ InstrumentColumnHeader::NET_VOLUME_TRADED, "Net Volume Trd" },
};

InstrumentDataModel::InstrumentDataModel(QObject *parent)
	: QAbstractTableModel(parent)
{
	initializeColor();
	setupMQSession();
	connect(this, &InstrumentDataModel::dataUpdated, this, &InstrumentDataModel::onDataUpdate, Qt::QueuedConnection);
	connect(this, &InstrumentDataModel::expiryUpdated, this, &InstrumentDataModel::onExpiryUpdate, Qt::QueuedConnection);
	connect(this, &InstrumentDataModel::newInstrument, this, &InstrumentDataModel::onDataGet, Qt::QueuedConnection);
	connect(this, &InstrumentDataModel::newExpiry, this, &InstrumentDataModel::onExpiryDataGet, Qt::QueuedConnection);
	connect(this, &InstrumentDataModel::deleteInstrument, this, &InstrumentDataModel::onDeleteInstrument, Qt::QueuedConnection);

	_updateImpliedVolTimer = new QTimer();
	_updateImpliedVolTimer->setInterval(2000);
	connect(_updateImpliedVolTimer, &QTimer::timeout,
		[this]()
		{
			for (auto & instrument : _data)
			{
				instrument->askImpliedVolatility = OptionPricingUtilities::getImpliedVolatility(BidAsk::ASK, *instrument, 0, 10000);
				instrument->bidImpliedVolatility = OptionPricingUtilities::getImpliedVolatility(BidAsk::BID, *instrument, 0, 10000);
			}
		});
	_updateImpliedVolTimer->start();

	_updateTheoreticalsTimer = new QTimer();
	_updateTheoreticalsTimer->setInterval(2000);
	connect(_updateTheoreticalsTimer, &QTimer::timeout,
		[this]()
		{
			int count = 0;
			for (auto & instrument : _data)
			{
				auto curve = VolatilityManagerModel::getInstance().getCurveByName(instrument->curveName);
				if (curve)
				{
					auto newVolatlity = curve->getY(static_cast<double>(instrument->strike) / instrument->minTickMultiplier);
					if (abs(instrument->theoreticalVolatility - newVolatlity) > EPSILON_FOR_EQUALITY_COMPARISON)
					{
						instrument->theoreticalVolatility = newVolatlity;
						emit dataChanged(index(count, static_cast<int>(InstrumentColumnHeader::THEORETICAL_VOLATILITY)),
							index(count, static_cast<int>(InstrumentColumnHeader::THEORETICAL_VOLATILITY)), { DisplayRole });
					}
				}
				auto newPrice = OptionPricingUtilities::getTheoreticalPrice(*instrument);
				if (abs(instrument->theoreticalPrice - newPrice) > EPSILON_FOR_EQUALITY_COMPARISON)
				{
					instrument->theoreticalPrice = newPrice;
					emit dataChanged(index(count, static_cast<int>(InstrumentColumnHeader::MARKET_BID_PRICE)),
						index(count, static_cast<int>(InstrumentColumnHeader::MARKET_BID_PRICE)), { TextColorRole });
					emit dataChanged(index(count, static_cast<int>(InstrumentColumnHeader::MARKET_ASK_PRICE)),
						index(count, static_cast<int>(InstrumentColumnHeader::MARKET_ASK_PRICE)), { TextColorRole });
					emit dataChanged(index(count, static_cast<int>(InstrumentColumnHeader::THEORETICAL_PRICE)),
						index(count, static_cast<int>(InstrumentColumnHeader::THEORETICAL_PRICE)), { DisplayRole });
				}
				auto newTheta = OptionPricingUtilities::getTheta(*instrument);
				if (abs(instrument->theta - newTheta) > EPSILON_FOR_EQUALITY_COMPARISON)
				{
					instrument->theta = newTheta;
					emit dataChanged(index(count, static_cast<int>(InstrumentColumnHeader::THETA)),
						index(count, static_cast<int>(InstrumentColumnHeader::THETA)), { DisplayRole });
				}
				auto newGamma = OptionPricingUtilities::getGamma(*instrument);
				if (abs(instrument->gamma - newGamma) > EPSILON_FOR_EQUALITY_COMPARISON)
				{
					instrument->gamma = newGamma;
					emit dataChanged(index(count, static_cast<int>(InstrumentColumnHeader::GAMMA)),
						index(count, static_cast<int>(InstrumentColumnHeader::GAMMA)), { DisplayRole });
				}
				auto newVega = OptionPricingUtilities::getVega(*instrument);
				if (abs(instrument->vega - newVega) > EPSILON_FOR_EQUALITY_COMPARISON)
				{
					instrument->vega = newVega;
					emit dataChanged(index(count, static_cast<int>(InstrumentColumnHeader::VEGA)),
						index(count, static_cast<int>(InstrumentColumnHeader::VEGA)), { DisplayRole });
				}
				auto newDelta = OptionPricingUtilities::getDelta(*instrument);
				if (abs(instrument->delta - newDelta) > EPSILON_FOR_EQUALITY_COMPARISON)
				{
					instrument->delta = newDelta;
					emit dataChanged(index(count, static_cast<int>(InstrumentColumnHeader::DELTA)),
						index(count, static_cast<int>(InstrumentColumnHeader::DELTA)), { DisplayRole });
				}
				++count;
			}
		});
	_updateTheoreticalsTimer->start();
}

void InstrumentDataModel::setupMQSession()
{
	auto settings = new QSettings(CONFIG_FILE_PATH, QSettings::IniFormat);
	_session = MessageService::getInstance().createSession(Session::AUTO_ACKNOWLEDGE);
	_destinationC2S.reset(_session->createQueue(settings->value("MessageService/client_side_demand").toString().toStdString()));
	_destinationS2C.reset(_session->createTopic(settings->value("MessageService/server_side_publish").toString().toStdString()));
	_consumer.reset(_session->createConsumer(_destinationS2C.get(), QString("Group=%1").arg((int)MessageGroup::INSTRUMENT).toStdString()));
	_consumer->setMessageListener(this);
	//_consumer.reset(_session->createConsumer(_destinationS2C.get()));
	_producer.reset(_session->createProducer(_destinationC2S.get()));
	_producer->setDeliveryMode(DeliveryMode::NON_PERSISTENT);
}

void InstrumentDataModel::onMessage(Message const* message_)
{
	MapMessage const* mapMessage = dynamic_cast<MapMessage const*>(message_);
	MessageType type = (MessageType)mapMessage->getByteProperty("Type");
	RespondResult result;
	switch (type)
	{
	case PUBLISH_INSTRUMENT:
		emit dataUpdated(shared_ptr<MapMessage>(dynamic_cast<MapMessage*>(mapMessage->clone())));
		break;
	case PUBLISH_EXPIRY:
		emit expiryUpdated(shared_ptr<MapMessage>(dynamic_cast<MapMessage*>(mapMessage->clone())));
		break;
	case DOWNLOAD_INSTRUMENT_BY_CONDITION:
		result = static_cast<RespondResult>(mapMessage->getByteProperty("Result"));
		emit downloadInstrumentByConditionFinish(result);
		break;
	case DELETE_INSTRUMENT_BY_CONDITION:
		result = static_cast<RespondResult>(mapMessage->getByteProperty("Result"));
		//emit deleteInstrumentByConditionFinish(result);
		break;
	case PUBLISH_NEW_INSTRUMENT:
		emit newInstrument(parseMessage(dynamic_cast<MapMessage*>(mapMessage->clone())));
		break;
	case PUBLISH_NEW_EXPIRY:
		emit newExpiry(parseExpiryMessage(dynamic_cast<MapMessage*>(mapMessage->clone())), false);
		break;
	case PUBLISH_DELETE_INSTRUMENT:
		emit deleteInstrument(shared_ptr<MapMessage>(dynamic_cast<MapMessage*>(mapMessage->clone())));
		break;
	default:
		break;
	}
}

std::shared_ptr<ExpiryData> InstrumentDataModel::parseExpiryMessage(cms::MapMessage const* message_)
{
	shared_ptr<ExpiryData> expiryData = make_shared<ExpiryData>();

	expiryData->exchangeId = static_cast<ExchangeId>(message_->getByte("exid"));
	expiryData->underlyingId = QString::fromStdString(message_->getString("ulid"));
	expiryData->expiryDate = longToDate(message_->getLong("expd"));
	expiryData->isDeleted = message_->getBoolean("idlt");
	expiryData->minTickMultiplier = message_->getInt("mtml");
	expiryData->baseOffset = message_->getInt("bost");
	expiryData->volOffset = message_->getInt("vost");
	expiryData->panicModeMultiplier = message_->getInt("pmdm");
	expiryData->spreadManualMultiplier = message_->getInt("smmt");
	expiryData->impliedBaseOffset = message_->getInt("ibos");

	return expiryData;
}

shared_ptr<InstrumentData> InstrumentDataModel::parseMessage(cms::MapMessage const* message_)
{
	shared_ptr<InstrumentData> rowData = make_shared<InstrumentData>();

	rowData->instrumentId = QString::fromStdString(message_->getString("inid"));
	rowData->platformId = static_cast<PlatformId>(message_->getByte("plid"));
	rowData->instrumentName = QString::fromStdString(message_->getString("innm"));
	rowData->expiryDate = longToDate(message_->getLong("expd"));
	rowData->multiplier = message_->getInt("mtpl");
	rowData->minTickMultiplier = message_->getInt("mtml");
	rowData->baseInstrumentMultiplier = message_->getInt("binm");
	rowData->kind = static_cast<CallPut>(message_->getByte("kind"));
	rowData->strike = message_->getInt("strk");
	rowData->underlyingId = QString::fromStdString(message_->getString("ulid"));
	rowData->preClosePrice = message_->getInt("pclp");
	rowData->preSettlePrice = message_->getInt("pstp");
	rowData->mintick = message_->getDouble("mitk");
	rowData->exchangeId = static_cast<ExchangeId>(message_->getInt("exid"));
	rowData->baseInstrumentId = QString::fromStdString(message_->getString("biid"));
	/*rowData->theoreticalPrice = message_->getInt("thpr") / (double)rowData->minTickMultiplier;
	rowData->theoreticalVolatility = message_->getInt("thvl") / (double)DOUBLE_MULTIPLIER;*/
	
	rowData->marketBidPrice = message_->getInt("mbdp");
	rowData->marketAskPrice = message_->getInt("makp");
	rowData->marketBidVolume = message_->getInt("mbdv");
	rowData->marketAskVolume = message_->getInt("makv");

	rowData->marketBidPrice2 = message_->getInt("mb2p");
	rowData->marketAskPrice2 = message_->getInt("ma2p");
	rowData->marketBidVolume2 = message_->getInt("mb2v");
	rowData->marketAskVolume2 = message_->getInt("ma2v");

	rowData->marketBidPrice3 = message_->getInt("mb3p");
	rowData->marketAskPrice3 = message_->getInt("ma3p");
	rowData->marketBidVolume3 = message_->getInt("mb3v");
	rowData->marketAskVolume3 = message_->getInt("ma3v");

	rowData->marketBidPrice4 = message_->getInt("mb4p");
	rowData->marketAskPrice4 = message_->getInt("ma4p");
	rowData->marketBidVolume4 = message_->getInt("mb4v");
	rowData->marketAskVolume4 = message_->getInt("ma4v");

	rowData->marketBidPrice5 = message_->getInt("mb5p");
	rowData->marketAskPrice5 = message_->getInt("ma5p");
	rowData->marketBidVolume5 = message_->getInt("mb5v");
	rowData->marketAskVolume5 = message_->getInt("ma5v");
	
	rowData->lastPriceOnMarket = message_->getInt("lpom");
	rowData->upperLimit = message_->getInt("ulim");
	rowData->lowerLimit = message_->getInt("llim");
	rowData->marketVolume = message_->getLong("mktv");
	rowData->marketTurnover = message_->getLong("mktt");
	rowData->tradingStatus = static_cast<InstrumentTradingStatus>(message_->getByte("tdst"));
	splitBytes(message_->getBytes("stid"), rowData->strategyId);
	splitBytes(message_->getBytes("lorp"), rowData->ownBidPrice);
	splitBytes(message_->getBytes("sorp"), rowData->ownAskPrice);
	splitBytes(message_->getBytes("lvol"), rowData->ownBidVolume);
	splitBytes(message_->getBytes("svol"), rowData->ownAskVolume);
	splitBytes(message_->getBytes("lovo"), rowData->ownBidOriginalVolume);
	splitBytes(message_->getBytes("sovo"), rowData->ownAskOriginalVolume);
	splitBytes(message_->getBytes("liin"), rowData->bidInternalOrderId);
	splitBytes(message_->getBytes("siin"), rowData->askInternalOrderId);
	splitBytes(message_->getBytes("bdal"), rowData->bidSideAllowed);
	splitBytes(message_->getBytes("akal"), rowData->askSideAllowed);
	splitBytes(message_->getBytes("aaca"), rowData->askSideTradesAutoClearAllowed);
	splitBytes(message_->getBytes("baca"), rowData->bidSideTradesAutoClearAllowed);
	splitBytes(message_->getBytes("bdtd"), rowData->bidSideTraded);
	splitBytes(message_->getBytes("aktd"), rowData->askSideTraded);
	splitBytes(message_->getBytes("bstc"), rowData->bidSideTradedToClear);
	splitBytes(message_->getBytes("astc"), rowData->askSideTradedToClear);
	splitBytes(message_->getBytes("bsst"), rowData->ownBidStatus);
	splitBytes(message_->getBytes("asst"), rowData->ownAskStatus);
	splitBytes(message_->getBytes("erid"), rowData->errorId);
	splitBytes(message_->getBytes("lots"), rowData->lots);
	rowData->longPosition = message_->getInt("lpos");
	rowData->shortPosition = message_->getInt("spos");
	splitBytes(message_->getBytes("rtrs"), rowData->retries);
	splitBytes(message_->getBytes("mart"), rowData->maxRetries);
	splitBytes(message_->getBytes("btfl"), rowData->bidTradingFlag);
	splitBytes(message_->getBytes("atfl"), rowData->askTradingFlag);

	splitBytes(message_->getBytes("sstv"), rowData->sensitivity);
	splitBytes(message_->getBytes("vobd"), rowData->volatilityBidSpread);
	splitBytes(message_->getBytes("voak"), rowData->volatilityAskSpread);
	splitBytes(message_->getBytes("bobd"), rowData->baseBidSpread);
	splitBytes(message_->getBytes("boak"), rowData->baseAskSpread);
	splitBytes(message_->getBytes("thbp"), rowData->theoreticalBidPrice);
	splitBytes(message_->getBytes("thap"), rowData->theoreticalAskPrice);
	rowData->bidOffset = message_->getInt("oBid");
	rowData->askOffset = message_->getInt("oAsk");
	rowData->offsetAdjustment = message_->getInt("osad");
	rowData->volatilityAdjustment = message_->getInt("voad");

	rowData->curveName = QString::fromStdString(message_->getString("crve"));
	rowData->optionPricingModel = static_cast<OptionPricingModel>(message_->getByte("opmd"));
	rowData->isExcludeFromCurveFitting = message_->getBoolean("exft");
	rowData->isDeleted = message_->getBoolean("idlt");
	rowData->numOfDigits = max<int>(0, ceil(-log10(rowData->mintick)));
	rowData->instrumentType = static_cast<InstrumentType>(message_->getByte("intp"));
	rowData->consolidatorType = static_cast<ConsolidatorType>(message_->getByte("cstp"));
	rowData->childInstrumentIds = QString::fromStdString(message_->getString("ciid")).split(INNER_LEVEL_1_DELIMINATOR);
	rowData->yieldcurveId = message_->getInt("ycid");
	rowData->minVolume = message_->getInt("mivo");
	rowData->isResponding = message_->getBoolean("ires");
	rowData->obligatedResponseSec = message_->getLong("obrs");
	rowData->maxResponseDelaySec = message_->getLong("mrds");
	rowData->maxTotalCancelCount = message_->getInt("mtqc");
	rowData->obligationFullfilCount = message_->getInt("offc");
	rowData->obligationCheckCount = message_->getInt("ockc");
	rowData->totalCancelCount = message_->getInt("tqct");
	rowData->totalSendCount = message_->getInt("tscc");
	rowData->selfOrderSentVolume = message_->getInt("sosv");
	//  [6/29/2020 liujl5]
	if (message_->itemExists("tpos"))
	{
		rowData->targetPosition = message_->getInt("tpos");
	}
	//  [7/21/2020 liujl5]
	if (message_->itemExists("bfdr"))
	{  
		rowData->bidFader = message_->getInt/*getDouble*/("bfdr");
	}
	if (message_->itemExists("afdr"))
	{
		rowData->askFader = message_->getInt/*getDouble*/("afdr");
	}
	if (message_->itemExists("nvtd"))
	{
		rowData->netVolumeTraded = message_->getInt("nvtd");
	}



	return rowData;
}

int InstrumentDataModel::rowCount(const QModelIndex &parent) const
{
	return _data.size();
}

int InstrumentDataModel::columnCount(const QModelIndex &parent) const
{
	return static_cast<int>(InstrumentColumnHeader::Count);
}

QVariant InstrumentDataModel::headerData(int section, Qt::Orientation orientation, int role) const
{
	int nColumns = static_cast<int>(InstrumentColumnHeader::Count);
	if (section < 0)
		return QVariant();
	if (role == DisplayRole)
	{
		if (orientation == Horizontal)
		{
			return columnHeaderText[static_cast<InstrumentColumnHeader>(section)];
		}
	}
	return QVariant();
}

QVariant InstrumentDataModel::data(const QModelIndex &index, int role) const
{
	if (!index.isValid())
		return QVariant();
	shared_ptr<InstrumentData> rowData = _data[index.row()];
	if (role == DisplayRole)
	{
		int instrumentNumOfDigits = rowData->numOfDigits;
		auto const pBaseInstrument = InstrumentDataModel::getInstance().getInstrumentById(rowData->baseInstrumentId);
		int baseInstrumentNumOfDigits = 0;
		if (pBaseInstrument)
			baseInstrumentNumOfDigits = pBaseInstrument->numOfDigits;
		else
			baseInstrumentNumOfDigits = instrumentNumOfDigits;
		switch (static_cast<InstrumentColumnHeader>(index.column()))
		{
		case InstrumentColumnHeader::INSTRUMENT_ID:
			return rowData->instrumentId;
		case InstrumentColumnHeader::BID_SIDE_TRADED:
			if (rowData->bidSideTraded[_level] == 0) return "";
			return rowData->bidSideTraded[_level];
		case InstrumentColumnHeader::BID_SIDE_TRADED_TO_CLEAR:
			if (rowData->bidSideTradedToClear[_level] == 0) return "";
			return rowData->bidSideTradedToClear[_level];
		case InstrumentColumnHeader::ASK_SIDE_TRADED_TO_CLEAR:
			if (rowData->askSideTradedToClear[_level] == 0) return "";
			return rowData->askSideTradedToClear[_level];
		case InstrumentColumnHeader::MARKET_BID_PRICE:
			if (rowData->marketBidVolume == 0) return "";
			return QString::number(rowData->marketBidPrice / (double)rowData->minTickMultiplier, 'f', instrumentNumOfDigits);
		case InstrumentColumnHeader::MARKET_ASK_PRICE:
			if (rowData->marketAskVolume == 0) return "";
			return QString::number(rowData->marketAskPrice / (double)rowData->minTickMultiplier, 'f', instrumentNumOfDigits);
		case InstrumentColumnHeader::MARKET_BID_VOLUME:
			if (rowData->marketBidVolume == 0)
				return "";
			return rowData->marketBidVolume;
		case InstrumentColumnHeader::MARKET_ASK_VOLUME:
			if (rowData->marketAskVolume == 0)
				return "";
			return rowData->marketAskVolume;

		case InstrumentColumnHeader::MARKET_BID_PRICE2:
			if (rowData->marketBidVolume2 == 0) return "";
			return QString::number(rowData->marketBidPrice2 / (double)rowData->minTickMultiplier, 'f', instrumentNumOfDigits);
		case InstrumentColumnHeader::MARKET_ASK_PRICE2:
			if (rowData->marketAskVolume2 == 0) return "";
			return QString::number(rowData->marketAskPrice2 / (double)rowData->minTickMultiplier, 'f', instrumentNumOfDigits);
		case InstrumentColumnHeader::MARKET_BID_VOLUME2:
			if (rowData->marketBidVolume2 == 0)
				return "";
			return rowData->marketBidVolume2;
		case InstrumentColumnHeader::MARKET_ASK_VOLUME2:
			if (rowData->marketAskVolume2 == 0)
				return "";
			return rowData->marketAskVolume2;
		case InstrumentColumnHeader::MARKET_BID_PRICE3:
			if (rowData->marketBidVolume3 == 0) return "";
			return QString::number(rowData->marketBidPrice3 / (double)rowData->minTickMultiplier, 'f', instrumentNumOfDigits);
		case InstrumentColumnHeader::MARKET_ASK_PRICE3:
			if (rowData->marketAskVolume3 == 0) return "";
			return QString::number(rowData->marketAskPrice3 / (double)rowData->minTickMultiplier, 'f', instrumentNumOfDigits);
		case InstrumentColumnHeader::MARKET_BID_VOLUME3:
			if (rowData->marketBidVolume3 == 0)
				return "";
			return rowData->marketBidVolume3;
		case InstrumentColumnHeader::MARKET_ASK_VOLUME3:
			if (rowData->marketAskVolume3 == 0)
				return "";
			return rowData->marketAskVolume3;

		case InstrumentColumnHeader::MARKET_BID_PRICE4:
			if (rowData->marketBidVolume4 == 0) return "";
			return QString::number(rowData->marketBidPrice4 / (double)rowData->minTickMultiplier, 'f', instrumentNumOfDigits);
		case InstrumentColumnHeader::MARKET_ASK_PRICE4:
			if (rowData->marketAskVolume4 == 0) return "";
			return QString::number(rowData->marketAskPrice4 / (double)rowData->minTickMultiplier, 'f', instrumentNumOfDigits);
		case InstrumentColumnHeader::MARKET_BID_VOLUME4:
			if (rowData->marketBidVolume4 == 0)
				return "";
			return rowData->marketBidVolume4;
		case InstrumentColumnHeader::MARKET_ASK_VOLUME4:
			if (rowData->marketAskVolume4 == 0)
				return "";
			return rowData->marketAskVolume4;

		case InstrumentColumnHeader::MARKET_BID_PRICE5:
			if (rowData->marketBidVolume5 == 0) return "";
			return QString::number(rowData->marketBidPrice5 / (double)rowData->minTickMultiplier, 'f', instrumentNumOfDigits);
		case InstrumentColumnHeader::MARKET_ASK_PRICE5:
			if (rowData->marketAskVolume5 == 0) return "";
			return QString::number(rowData->marketAskPrice5 / (double)rowData->minTickMultiplier, 'f', instrumentNumOfDigits);
		case InstrumentColumnHeader::MARKET_BID_VOLUME5:
			if (rowData->marketBidVolume5 == 0)
				return "";
			return rowData->marketBidVolume5;
		case InstrumentColumnHeader::MARKET_ASK_VOLUME5:
			if (rowData->marketAskVolume5 == 0)
				return "";
			return rowData->marketAskVolume5;

		case InstrumentColumnHeader::OWN_BID_PRICE1:
			return QString::number(rowData->ownBidPrice[_level] / (double)rowData->minTickMultiplier, 'f', instrumentNumOfDigits);
			break;
		case InstrumentColumnHeader::OWN_ASK_PRICE1:
			return QString::number(rowData->ownAskPrice[_level] / (double)rowData->minTickMultiplier, 'f', instrumentNumOfDigits);
			break;
		case InstrumentColumnHeader::OWN_BID_VOLUME1:
			switch (rowData->ownBidStatus[_level])
			{
			case OrderStatus::DELETED:
			case OrderStatus::FILLED:
			case OrderStatus::PARTIAL_DELETED:
			case OrderStatus::INSERT_FAILED:
			case OrderStatus::READY:
				return QVariant();
			default:
				return rowData->ownBidVolume[_level];
			}
			break;
		case InstrumentColumnHeader::OWN_ASK_VOLUME1:
			switch (rowData->ownAskStatus[_level])
			{
			case OrderStatus::DELETED:
			case OrderStatus::FILLED:
			case OrderStatus::PARTIAL_DELETED:
			case OrderStatus::INSERT_FAILED:
			case OrderStatus::READY:
				return QVariant();
			default:
				return rowData->ownAskVolume[_level];
			}
			break;
		case InstrumentColumnHeader::BID_ORDER_ID:
			switch (rowData->ownBidStatus[_level])
			{
			case OrderStatus::DELETED:
			case OrderStatus::FILLED:
			case OrderStatus::PARTIAL_DELETED:
			case OrderStatus::INSERT_FAILED:
			case OrderStatus::READY:
				return QVariant();
			default:
				//return rowData->bidOrderId[_level];
				return QVariant();
			}
			break;
		case InstrumentColumnHeader::ASK_ORDER_ID:
			switch (rowData->ownAskStatus[_level])
			{
			case OrderStatus::DELETED:
			case OrderStatus::FILLED:
			case OrderStatus::PARTIAL_DELETED:
			case OrderStatus::INSERT_FAILED:
			case OrderStatus::READY:
				return QVariant();
			default:
				//return rowData->askOrderId[_level];
				return QVariant();
			}
			break;
		case InstrumentColumnHeader::BID_STATUS:
			return OrderStatusText[rowData->ownBidStatus[_level]];
			break;
		case InstrumentColumnHeader::ASK_STATUS:
			return OrderStatusText[rowData->ownAskStatus[_level]];
			break;
		case InstrumentColumnHeader::ASK_SIDE_TRADED:
			if (rowData->askSideTraded[_level] == 0) return "";
			return rowData->askSideTraded[_level];
		case InstrumentColumnHeader::BID_SIDE_ALLOWED:
			return rowData->bidSideAllowed[_level];
			break;
		case InstrumentColumnHeader::ASK_SIDE_ALLOWED:
			return rowData->askSideAllowed[_level];
			break;
		case InstrumentColumnHeader::BID_SIDE_AUTO_CLEAR_ALLOWED:
			return rowData->bidSideTradesAutoClearAllowed[_level];
			break;
		case InstrumentColumnHeader::ASK_SIDE_AUTO_CLEAR_ALLOWED:
			return rowData->askSideTradesAutoClearAllowed[_level];
			break;
		case InstrumentColumnHeader::UPDATE_TIME:
			return rowData->updateTime;
			break;
		case InstrumentColumnHeader::LONG_POSITION:
			if (rowData->longPosition == 0) return "";
			return rowData->longPosition;
		case InstrumentColumnHeader::SHORT_POSITION:
			if (rowData->shortPosition == 0) return "";
			return rowData->shortPosition;
		case InstrumentColumnHeader::ASK_TRADING_FLAG:
			return rowData->askTradingFlag[_level];
			break;
		case InstrumentColumnHeader::BID_TRADING_FLAG:
			return rowData->bidTradingFlag[_level];
			break;
		case InstrumentColumnHeader::MAX_RETIRES:
			return rowData->maxRetries[_level];
			break;
		case InstrumentColumnHeader::RETIRES:
			if (rowData->retries[_level] == 0) return "";
			return rowData->retries[_level];
		case InstrumentColumnHeader::ERROR_ID:
			return ERROR_MESSAGE_LOOKUP[rowData->errorId[_level]];
			break;
		case InstrumentColumnHeader::UNDERLYING_ID:
			return rowData->underlyingId;
			break;
		case InstrumentColumnHeader::STRIKE:
			return QString::number(rowData->strike / (double)rowData->minTickMultiplier, 'f', baseInstrumentNumOfDigits);
			break;
		case InstrumentColumnHeader::EXPIRY_DATE:
			return rowData->expiryDate.toString("yyyy-MM-dd");
			break;
		case InstrumentColumnHeader::CALL_PUT:
			return CallPutText[rowData->kind];
			break;
		case InstrumentColumnHeader::LOTS:
			return rowData->lots[_level];
			break;
		case InstrumentColumnHeader::MULTIPLIER:
			return rowData->multiplier;
			break;
		case InstrumentColumnHeader::EXCHANGE_ID:
			return ExchangeIdText[rowData->exchangeId];
			break;
		case InstrumentColumnHeader::THEORETICAL_VOLATILITY:
			return QString::number((double)rowData->theoreticalVolatility * 100, 'f', 2);
		case InstrumentColumnHeader::THEORETICAL_PRICE:
			return QString::number(rowData->theoreticalPrice, 'f', instrumentNumOfDigits + 1);
		case InstrumentColumnHeader::BASE_OFFSET:
			if (rowData->pExpiryData->baseOffset == 0) return "";
			return QString::number((double)rowData->pExpiryData->baseOffset / rowData->minTickMultiplier, 'f', instrumentNumOfDigits);
		case InstrumentColumnHeader::OFFSET_ADJUSTMENT:
			if (rowData->offsetAdjustment == 0) return "";
			return QString::number((double)rowData->offsetAdjustment / rowData->minTickMultiplier, 'f', instrumentNumOfDigits);
		case InstrumentColumnHeader::VOL_OFFSET:
			if (rowData->pExpiryData->volOffset == 0) return "";
			return (double)rowData->pExpiryData->volOffset / DOUBLE_MULTIPLIER * 100;
		case InstrumentColumnHeader::VOLATILITY_ADJUSTMENT:
			if (rowData->volatilityAdjustment == 0) return "";
			return (double)rowData->volatilityAdjustment / DOUBLE_MULTIPLIER * 100;
		case InstrumentColumnHeader::CURVE_ID:
			return rowData->curveName;
		case InstrumentColumnHeader::THETA:
			if (rowData->theta == 0) return "";
			return QString::number(rowData->theta, 'f', 4);
		case InstrumentColumnHeader::VEGA:
			if (rowData->vega == 0) return "";
			return QString::number(rowData->vega, 'f', 4);
		case InstrumentColumnHeader::DELTA:
			if (rowData->delta == 0) return "";
			return QString::number(rowData->delta, 'f', 4);
		case InstrumentColumnHeader::GAMMA:
			if (rowData->gamma == 0) return "";
			return QString::number(rowData->gamma, 'f', 4);
		case InstrumentColumnHeader::SENSITIVITY:
			if (rowData->sensitivity[_level] == 0) return "";
			return QString::number((double)rowData->sensitivity[_level] / 10, 'f', 1);
		case InstrumentColumnHeader::VOLATILITY_BID_SPREAD:
			if (rowData->volatilityBidSpread[_level] == 0) return "";
			return QString::number((double)rowData->volatilityBidSpread[_level] / DOUBLE_MULTIPLIER * 100, 'f', 2);
		case InstrumentColumnHeader::VOLATILITY_ASK_SPREAD:
			if (rowData->volatilityAskSpread[_level] == 0) return "";
			return QString::number((double)rowData->volatilityAskSpread[_level] / DOUBLE_MULTIPLIER * 100, 'f', 2);
		case InstrumentColumnHeader::PANIC_MODE_MULTIPLIER:
		{
			if (rowData->pExpiryData->panicModeMultiplier == DOUBLE_MULTIPLIER) return "";
			int digitNum = 1;
			if (rowData->pExpiryData->panicModeMultiplier % 10) digitNum = 4;
			else if (rowData->pExpiryData->panicModeMultiplier % 100) digitNum = 3;
			else if (rowData->pExpiryData->panicModeMultiplier % 1000) digitNum = 2;
			return QString::number((double)rowData->pExpiryData->panicModeMultiplier / DOUBLE_MULTIPLIER, 'f', digitNum);
		}
		case InstrumentColumnHeader::SPREAD_MANUAL_MULTIPLIER:
		{
			if (rowData->pExpiryData->spreadManualMultiplier == DOUBLE_MULTIPLIER) return "";
			int digitNum = 1;
			if (rowData->pExpiryData->spreadManualMultiplier % 10) digitNum = 4;
			else if (rowData->pExpiryData->spreadManualMultiplier % 100) digitNum = 3;
			else if (rowData->pExpiryData->spreadManualMultiplier % 1000) digitNum = 2;
			return QString::number((double)rowData->pExpiryData->spreadManualMultiplier / DOUBLE_MULTIPLIER, 'f', digitNum);
		}
		case InstrumentColumnHeader::THEORETICAL_BID_PRICE:
			if (rowData->theoreticalBidPrice[_level] == -1) return "";
			return QString::number((double)rowData->theoreticalBidPrice[_level] / rowData->minTickMultiplier, 'f', instrumentNumOfDigits);
		case InstrumentColumnHeader::THEORETICAL_ASK_PRICE:
			if (rowData->theoreticalAskPrice[_level] == -1) return "";
			return QString::number((double)rowData->theoreticalAskPrice[_level] / rowData->minTickMultiplier, 'f', instrumentNumOfDigits);
		case InstrumentColumnHeader::BASEBIDSPREAD:
			if (rowData->baseBidSpread[_level] == 0) return "";
			return QString::number((double)rowData->baseBidSpread[_level] / rowData->minTickMultiplier, 'f', instrumentNumOfDigits);
		case InstrumentColumnHeader::BASEASKSPREAD:
			if (rowData->baseAskSpread[_level] == 0) return "";
			return QString::number((double)rowData->baseAskSpread[_level] / rowData->minTickMultiplier, 'f', instrumentNumOfDigits);
		case InstrumentColumnHeader::BIDOFFSET:
			if (rowData->bidOffset == 0) return "";
			return QString::number((double)rowData->bidOffset / rowData->minTickMultiplier, 'f', instrumentNumOfDigits);
		case InstrumentColumnHeader::ASKOFFSET:
			if (rowData->askOffset == 0) return "";
			return QString::number((double)rowData->askOffset / rowData->minTickMultiplier, 'f', instrumentNumOfDigits);
		case InstrumentColumnHeader::BEST_BID:
			return (double)rowData->ownBestBid / rowData->minTickMultiplier;
		case InstrumentColumnHeader::BEST_ASK:
			return (double)rowData->ownBestAsk / rowData->minTickMultiplier;
		case InstrumentColumnHeader::BASE_INSTRUMENT_ID:
			return rowData->baseInstrumentId;
		case InstrumentColumnHeader::OPTION_PRICING_MODEL:
			return OptionPricingModelText[rowData->optionPricingModel];
		case InstrumentColumnHeader::IS_CONTINUOUS_BIDDING:
			return rowData->isContinuousBidding;
		case InstrumentColumnHeader::YIELDCURVE_ID:
			return rowData->yieldcurveId;
		case InstrumentColumnHeader::LAST_PRICE_ON_MARKET:
			return QString::number(rowData->lastPriceOnMarket / (double)rowData->minTickMultiplier, 'f', instrumentNumOfDigits);
		case InstrumentColumnHeader::UPPER_LIMIT:
			return QString::number(rowData->upperLimit / (double)rowData->minTickMultiplier, 'f', instrumentNumOfDigits);
		case InstrumentColumnHeader::LOWER_LIMIT:
			return QString::number(rowData->lowerLimit / (double)rowData->minTickMultiplier, 'f', instrumentNumOfDigits);
		case InstrumentColumnHeader::PRE_SETTLE_PRICE:
			return QString::number(rowData->preSettlePrice / (double)rowData->minTickMultiplier, 'f', instrumentNumOfDigits);
		case InstrumentColumnHeader::BASE_INSTRUMENT_MULTIPLIER:
			return rowData->baseInstrumentMultiplier;
		case InstrumentColumnHeader::PAIR_INDEX:
			return rowData->pairPtr.lock() ? rowData->pairPtr.lock()->instrumentId : "";
		case InstrumentColumnHeader::INSTRUMENT_TYPE:
			return INSTRUMENT_TYPE_TEXT[rowData->instrumentType];
		case InstrumentColumnHeader::CONSOLIDATOR_TYPE:
			return CONSOLIDATOR_TYPE_TEXT[rowData->consolidatorType];
		case InstrumentColumnHeader::TRADING_STATUS:
			return InstrumentTradingStatusText[rowData->tradingStatus];
		case InstrumentColumnHeader::MIN_VOLUME:
			return rowData->minVolume;
		case InstrumentColumnHeader::IS_RESPONDING:
			return rowData->isResponding;
		case InstrumentColumnHeader::OBLIGATED_RESPONSE_SEC:
			return rowData->obligatedResponseSec;
		case InstrumentColumnHeader::MAX_RESPONSE_DELAY_SEC:
			return rowData->maxResponseDelaySec;
		case InstrumentColumnHeader::TOTAL_CANCEL_COUNT:
			return rowData->totalCancelCount;
		case InstrumentColumnHeader::MAX_TOTAL_CANCEL_COUNT:
			return rowData->maxTotalCancelCount;
		case InstrumentColumnHeader::MARKET_VOLUME:
			return rowData->marketVolume;
		case InstrumentColumnHeader::MARKET_TURNOVER:
			return rowData->marketTurnover;
		case InstrumentColumnHeader::TARGET_POSITION: 
			return rowData->targetPosition;
		case InstrumentColumnHeader::BID_FADER:
			return QString::number((double)rowData->bidFader / rowData->minTickMultiplier, 'f', instrumentNumOfDigits);
			//return rowData->bidFader; 
		case InstrumentColumnHeader::ASK_FADER:
			return QString::number((double)rowData->askFader / rowData->minTickMultiplier, 'f', instrumentNumOfDigits);
			//return rowData->askFader;  
		case InstrumentColumnHeader::NET_VOLUME_TRADED: 
			return rowData->netVolumeTraded;  
		case InstrumentColumnHeader::MID_SEPERATOR:
			return getMidSeperatorText(rowData);
		default:
			return QVariant();
		}
	}
	else if (role == BackgroundRole)
	{
		switch (static_cast<InstrumentColumnHeader>(index.column()))
		{
		case InstrumentColumnHeader::BID_STATUS:
			switch (rowData->ownBidStatus[_level])
			{
			case OrderStatus::READY:
			case OrderStatus::FILLED:
			case OrderStatus::PARTIAL_DELETED:
			case OrderStatus::DELETED:
				return QColor(Qt::darkGreen);
			case OrderStatus::PENDING_ADD:
			case OrderStatus::PENDING_DELETE:
				return QColor(Qt::blue);
			case OrderStatus::PARTIAL_FILLED:
			case OrderStatus::EXCHANGE_ORDER:
				return QColor(Qt::yellow);
			case OrderStatus::INSERT_FAILED:
			case OrderStatus::DELETE_FAILED:
				return QColor(Qt::red);
			default:
				break;
			}
			break;
		case InstrumentColumnHeader::ASK_STATUS:
			switch (rowData->ownAskStatus[_level])
			{
			case OrderStatus::READY:
			case OrderStatus::FILLED:
			case OrderStatus::PARTIAL_DELETED:
			case OrderStatus::DELETED:
				return QColor(Qt::darkGreen);
			case OrderStatus::PENDING_ADD:
			case OrderStatus::PENDING_DELETE:
				return QColor(Qt::blue);
			case OrderStatus::PARTIAL_FILLED:
			case OrderStatus::EXCHANGE_ORDER:
				return QColor(Qt::yellow);
			case OrderStatus::INSERT_FAILED:
			case OrderStatus::DELETE_FAILED:
				return QColor(Qt::red);
			default:
				break;
			}
			break;
		case InstrumentColumnHeader::BID_SIDE_TRADED:
			if (rowData->bidSideTraded[_level] >= rowData->bidSideAllowed[_level])
				return QColor(Qt::darkGreen);
			else if (rowData->bidSideTraded[_level])
				return QColor(Qt::green);
			break;
		case InstrumentColumnHeader::ASK_SIDE_TRADED:
			if (rowData->askSideTraded[_level] >= rowData->askSideAllowed[_level])
				return QColor(Qt::darkGreen);
			else if (rowData->askSideTraded[_level])
				return QColor(Qt::green);
			break;
		case InstrumentColumnHeader::BID_SIDE_TRADED_TO_CLEAR:
			if (rowData->bidSideTradedToClear[_level] >= rowData->bidSideTradesAutoClearAllowed[_level])
				return QColor(Qt::darkGreen);
			else if (rowData->bidSideTradedToClear[_level])
				return QColor(Qt::green);
			break;
		case InstrumentColumnHeader::ASK_SIDE_TRADED_TO_CLEAR:
			if (rowData->askSideTradedToClear[_level] >= rowData->askSideTradesAutoClearAllowed[_level])
				return QColor(Qt::darkGreen);
			else if (rowData->askSideTradedToClear[_level])
				return QColor(Qt::green);
			break;
		case InstrumentColumnHeader::RETIRES:
			if (rowData->retries[_level] >= rowData->maxRetries[_level])
				return QColor(Qt::red);
			break;
		case InstrumentColumnHeader::TOTAL_CANCEL_COUNT:
			if (rowData->totalCancelCount >= rowData->maxTotalCancelCount)
				return QColor(Qt::red);
			break;
		case InstrumentColumnHeader::PANIC_MODE_MULTIPLIER:
			if(rowData->pExpiryData->panicModeMultiplier > DOUBLE_MULTIPLIER)
				return QColor(Qt::red);
			else if (rowData->pExpiryData->panicModeMultiplier < DOUBLE_MULTIPLIER)
				return QColor(Qt::green);
			break;
		case InstrumentColumnHeader::SPREAD_MANUAL_MULTIPLIER:
			if (rowData->pExpiryData->spreadManualMultiplier > DOUBLE_MULTIPLIER)
				return QColor(Qt::red);
			else if (rowData->pExpiryData->spreadManualMultiplier < DOUBLE_MULTIPLIER)
				return QColor(Qt::green);
			break;
		case InstrumentColumnHeader::BID_TRADING_FLAG:
			if (rowData->bidTradingFlag[_level])
			{
				return QColor(Qt::darkGreen);
			}
			break;
		case InstrumentColumnHeader::ASK_TRADING_FLAG:
			if (rowData->askTradingFlag[_level])
			{
				return QColor(Qt::darkGreen);
			}
			break;
		case InstrumentColumnHeader::OWN_ASK_PRICE1:
		case InstrumentColumnHeader::OWN_BID_PRICE1:
			if (rowData->isContinuousBidding && !OptionPricingUtilities::obligationChecker(rowData, _level)) return QColor(Qt::red);
			break;
		case InstrumentColumnHeader::MID_SEPERATOR:
			return getMidSeperatorColor(rowData);
			break;
		case InstrumentColumnHeader::MARKET_BID_PRICE:
			return rowData->pMarketDataColorHandler->bidPriceColor;
		case InstrumentColumnHeader::MARKET_ASK_PRICE:
			return rowData->pMarketDataColorHandler->askPriceColor;
		case InstrumentColumnHeader::MARKET_BID_VOLUME:
			return rowData->pMarketDataColorHandler->bidVolumeColor;
		case InstrumentColumnHeader::MARKET_ASK_VOLUME:
			return rowData->pMarketDataColorHandler->askVolumeColor;

		case InstrumentColumnHeader::MARKET_BID_PRICE2:
			return rowData->pMarketDataColorHandler->bidPrice2Color;
		case InstrumentColumnHeader::MARKET_ASK_PRICE2:
			return rowData->pMarketDataColorHandler->askPrice2Color;
		case InstrumentColumnHeader::MARKET_BID_VOLUME2:
			return rowData->pMarketDataColorHandler->bidVolume2Color;
		case InstrumentColumnHeader::MARKET_ASK_VOLUME2:
			return rowData->pMarketDataColorHandler->askVolume2Color;

		case InstrumentColumnHeader::MARKET_BID_PRICE3:
			return rowData->pMarketDataColorHandler->bidPrice3Color;
		case InstrumentColumnHeader::MARKET_ASK_PRICE3:
			return rowData->pMarketDataColorHandler->askPrice3Color;
		case InstrumentColumnHeader::MARKET_BID_VOLUME3:
			return rowData->pMarketDataColorHandler->bidVolume3Color;
		case InstrumentColumnHeader::MARKET_ASK_VOLUME3:
			return rowData->pMarketDataColorHandler->askVolume3Color;

		case InstrumentColumnHeader::MARKET_BID_PRICE4:
			return rowData->pMarketDataColorHandler->bidPrice4Color;
		case InstrumentColumnHeader::MARKET_ASK_PRICE4:
			return rowData->pMarketDataColorHandler->askPrice4Color;
		case InstrumentColumnHeader::MARKET_BID_VOLUME4:
			return rowData->pMarketDataColorHandler->bidVolume4Color;
		case InstrumentColumnHeader::MARKET_ASK_VOLUME4:
			return rowData->pMarketDataColorHandler->askVolume4Color;

		case InstrumentColumnHeader::MARKET_BID_PRICE5:
			return rowData->pMarketDataColorHandler->bidPrice5Color;
		case InstrumentColumnHeader::MARKET_ASK_PRICE5:
			return rowData->pMarketDataColorHandler->askPrice5Color;
		case InstrumentColumnHeader::MARKET_BID_VOLUME5:
			return rowData->pMarketDataColorHandler->bidVolume5Color;
		case InstrumentColumnHeader::MARKET_ASK_VOLUME5:
			return rowData->pMarketDataColorHandler->askVolume5Color;

		case InstrumentColumnHeader::MARKET_VOLUME:
			return rowData->pMarketDataColorHandler->marketVolumeColor;
		case InstrumentColumnHeader::IS_RESPONDING:
			if (rowData->isResponding) return QColor(Qt::darkGreen);
		default:
			break;
		}
		return getBackgroundColorByColumn(index.column());
	}
	else if (role == TextColorRole)
	{
		switch (static_cast<InstrumentColumnHeader>(index.column()))
		{
		case InstrumentColumnHeader::MARKET_BID_PRICE:
			switch (rowData->ownBidStatus[_level])
			{
			case OrderStatus::EXCHANGE_ORDER:
			case OrderStatus::PARTIAL_FILLED:
			case OrderStatus::PENDING_DELETE:
				if (rowData->ownBidPrice[_level] == rowData->marketBidPrice) return QColor(Qt::green);
				break;
			default:
				break;
			}
			if (rowData->underlyingId == "m")
			{
				if (rowData->marketBidPrice / (double)rowData->minTickMultiplier >= rowData->theoreticalAskPrice[_level] / (double)rowData->minTickMultiplier && rowData->marketBidPrice / (double)rowData->minTickMultiplier >= rowData->theoreticalPrice)
					return QColor(Qt::blue);
			}
			else
			{
				if (rowData->marketBidPrice / (double)rowData->minTickMultiplier >= rowData->theoreticalPrice)
					return QColor(Qt::blue);
			}
			break;
		case InstrumentColumnHeader::MARKET_ASK_PRICE:
			switch (rowData->ownAskStatus[_level])
			{
			case OrderStatus::EXCHANGE_ORDER:
			case OrderStatus::PARTIAL_FILLED:
			case OrderStatus::PENDING_DELETE:
				if (rowData->ownAskPrice[_level] == rowData->marketAskPrice) return QColor(Qt::green);
				break;
			default:
				break;
			}
			if (rowData->underlyingId == "m")
			{
				if (rowData->marketAskPrice / (double)rowData->minTickMultiplier <= rowData->theoreticalBidPrice[_level] / (double)rowData->minTickMultiplier && rowData->marketAskPrice / (double)rowData->minTickMultiplier <= rowData->theoreticalPrice)
					return QColor(Qt::blue);
			}
			else
			{
				if (rowData->marketAskPrice / (double)rowData->minTickMultiplier <= rowData->theoreticalPrice)
					return QColor(Qt::blue);
			}
			break;
		default:
			break;
		}
		return getTextColorByColumn(index.column());
	}
	else if (role == Qt::TextAlignmentRole)
	{
		switch (static_cast<InstrumentColumnHeader>(index.column()))
		{
		case InstrumentColumnHeader::MID_SEPERATOR:
			return Qt::AlignCenter;
		default:
			return Qt::AlignRight;
		}
	}
	else if (role == Qt::FontRole)
	{
		switch (static_cast<InstrumentColumnHeader>(index.column()))
		{
		case InstrumentColumnHeader::MID_SEPERATOR:
			if (rowData->isATMOption)
			{
				QFont boldFont = QFont();
				boldFont.setBold(true);
				return boldFont;
			}
			break;
		default:
			return QFont();
		}
	}
	else if (role == UserRole)
	{
		shared_ptr<InstrumentData> rowData = _data[index.row()];
		return QVariant::fromValue(rowData);
	}
	
	return QVariant();
}

bool InstrumentDataModel::initializeData()
{
	beginResetModel();
	_data.clear();
	_dataMap.clear();
	_optionTreeMap.clear();
	_expiryData.clear();

	_expiryData.push_back(make_shared<ExpiryData>());

	unique_ptr<Session> session(MessageService::getInstance().createSession());
	unique_ptr<MapMessage> message(session->createMapMessage());
	message->setByteProperty("Group", static_cast<int>(MessageGroup::INSTRUMENT));
	message->setByteProperty("Type", QUERY_ALL_INSTRUMENTS);
	unique_ptr<TemporaryQueue> tmpQueue(session->createTemporaryQueue());
	unique_ptr<MessageConsumer> tmpConsumer(session->createConsumer(tmpQueue.get()));
	message->setCMSReplyTo(tmpQueue.get());
	_producer->send(message.get());
	string messageId = message->getCMSMessageID();

	/*QMessageBox messageBox;
	messageBox.setText("Initializing Instrument...");
	messageBox.setWindowTitle("Initializing");
	messageBox.setStandardButtons(QMessageBox::Cancel);
	messageBox.show();
	auto stopWaiting = [&tmpConsumer, &messageBox](QAbstractButton* button)
	{
		if (messageBox.buttonRole(button) == QMessageBox::RejectRole)
			tmpConsumer->close();
	};
	connect(&messageBox, &QMessageBox::buttonClicked, stopWaiting);*/

	bool isLast = false;
	int index = 0;
	try
	{
		while (true)
		{
			unique_ptr<MapMessage> message = unique_ptr<MapMessage>(dynamic_cast<MapMessage*>(tmpConsumer->receiveNoWait()));
			if (message)
			{
				isLast = message->getBoolean("IsLast");
				if (isLast)
					break;
				if (message->getBoolean("IsInstrument"))
				{
					onDataGet(parseMessage(message.get()));
				}
				else
				{
					onExpiryDataGet(parseExpiryMessage(message.get()), true);
				}
			}
			if (++index%10 == 0)
			{
				QCoreApplication::processEvents();
			}
		}
	}
	catch (cms::IllegalStateException const& e)
	{
		//QMessageBox::warning(0, "IllegalStateException", e.what(), QMessageBox::Ok);
		return false;
	}
	if (isLast)
	{
		QMap<QString, double> baseFutureMap;
		QMap<QString, QMap<int, QVector<std::shared_ptr<InstrumentData>>>> strikeMap;
		for (auto& pInstrument : _data)
		{
			pInstrument->pBaseInstrument = _dataMap.value(pInstrument->baseInstrumentId, shared_ptr<InstrumentData>{});
			if (pInstrument->instrumentType == InstrumentType::Options)
			{
				pInstrument->isContinuousBidding = true;
			}
			else
			{
				pInstrument->isContinuousBidding = false;
			}

			if (pInstrument->instrumentType == InstrumentType::Futures)
			{
				baseFutureMap[pInstrument->instrumentId] = (double)pInstrument->preSettlePrice / pInstrument->minTickMultiplier;
			}
			else
			{
				//这里涉及到期权对应期货标的的确定，目前易盛是用-分割，非易盛取前6位(要增鲁)
				QString baseFutureInstrumentId;
				if (pInstrument->instrumentId.split("-").size() > 1)
				{
					baseFutureInstrumentId = pInstrument->instrumentId.split("-")[0];
				}
				else
				{
					baseFutureInstrumentId = pInstrument->instrumentId.left(6);
				}
				strikeMap[baseFutureInstrumentId][pInstrument->strike].push_back(pInstrument);
			}

			if (pInstrument->instrumentType == InstrumentType::Options)
			{
				QString expiryKey = ExchangeIdText[pInstrument->exchangeId] + "-" + pInstrument->underlyingId + "-" + pInstrument->expiryDate.toString("yyyyMMdd");
				pInstrument->pExpiryData = _expiryDataMap[expiryKey];
			}
			//else
			//{
			//	pInstrument->pExpiryData = _expiryData[0];
			//}
		}

		//确定ATM合约
		for (auto& baseKey : strikeMap.keys())
		{
			if (baseFutureMap.keys().contains(baseKey))
			{
				double preSettlePrice = baseFutureMap[baseKey];
				if (preSettlePrice <= 0) continue;
				auto& strikes = strikeMap[baseKey].keys();
				if (!strikes.size()) continue;
				qSort(strikes);
				int ATMStrike = 0;
				if ((double)strikes[0] / strikeMap[baseKey][strikes[0]][0]->minTickMultiplier >= preSettlePrice)
				{
					ATMStrike = strikes[0];
				}
				else
				{
					bool foundFlag = false;
					for (int i = 0; i < strikes.size() - 1; ++i)
					{
						double preStrike = (double)strikes[i] / strikeMap[baseKey][strikes[i]][0]->minTickMultiplier;
						double proStrike = (double)strikes[i + 1] / strikeMap[baseKey][strikes[i + 1]][0]->minTickMultiplier;
						if (preStrike < preSettlePrice && proStrike >= preSettlePrice)
						{
							if (preSettlePrice >= (preStrike + proStrike) / 2)
							{
								ATMStrike = strikes[i + 1];
							}
							else
							{
								ATMStrike = strikes[i];
							}
							foundFlag = true;
							break;
						}
					}
					if (!foundFlag)
					{
						ATMStrike = strikes[strikes.size() - 1];
					}
				}
				for (auto& pVec : strikeMap[baseKey])
				{
					for (auto& pIns : pVec)
					{
						if (pIns->strike == ATMStrike)
						{
							pIns->isATMOption = true;
						}
						else
						{
							pIns->isATMOption = false;
						}
					}
				}
			}
		}

		endResetModel();

		_saveVolSnapShortTimer = new QTimer;
		_saveVolSnapShortTimer->setInterval(1000);
		connect(_saveVolSnapShortTimer, &QTimer::timeout, this, &InstrumentDataModel::saveData);
		_saveVolSnapShortTimer->start();

		_isDataInitialized = true;

		//  [8/2/2020 liujl5] 
		_event_savefile = CreateEvent(NULL,false,true,NULL);
		QtConcurrent::run(this,&InstrumentDataModel::doSaveFileWork);

		connect(qApp, &QApplication::lastWindowClosed, [&]() {
			run_flag = false;
			SetEvent(_event_savefile);
		});

		return true;
	}
	else
	{
		endResetModel();
		return false;
	}
}

void InstrumentDataModel::doSaveFileWork() {
	QSharedPointer<QFile> file_snapShot;
	QSharedPointer<QTextStream> txtOutput_snapShot;
	QSharedPointer<QFile> file_impliedVol;
	QSharedPointer<QTextStream> txtOutput_impliedVol; 

	QDate writeDate;
	while (run_flag) {
		QStringList tempVolatilitysnapShots;
		QStringList tempVolatilityImpliedVols;
		if (_writefile_flag)
		{
			{
				QMutexLocker _loker(&_mutex_savefile);
				if (!_volatilitysnapShots.isEmpty())
				{
					tempVolatilitysnapShots.swap(_volatilitysnapShots);
				}
				if (!_volatilityImpliedVols.isEmpty())
				{
					tempVolatilityImpliedVols.swap(_volatilityImpliedVols);
				}
			}

			if (!tempVolatilitysnapShots.isEmpty()
				|| !tempVolatilityImpliedVols.isEmpty())
			{
				if (txtOutput_snapShot == Q_NULLPTR
					|| txtOutput_impliedVol == Q_NULLPTR
					|| writeDate != QDate::currentDate())
				{
					QString tempDirPath = QCoreApplication::applicationDirPath() + QDir::separator() + "TempData";
					if (!QDir(tempDirPath).exists())
					{
						QDir::current().mkdir(tempDirPath);
					}
					file_snapShot = QSharedPointer<QFile>(new QFile(tr("%1/volatilitySnapShotCache%2.log")
						.arg(tempDirPath).arg(QDate::currentDate().toString("yyyyMMdd"))));
					file_snapShot->open(QIODevice::ReadWrite | QIODevice::Append);
					txtOutput_snapShot = QSharedPointer<QTextStream>(new QTextStream(file_snapShot.data()));

					file_impliedVol = QSharedPointer<QFile>(new QFile(tr("%1/volatilityImpliedVolCache%2.log")
						.arg(tempDirPath).arg(QDate::currentDate().toString("yyyyMMdd"))));
					file_impliedVol->open(QIODevice::ReadWrite | QIODevice::Append);
					txtOutput_impliedVol = QSharedPointer<QTextStream>(new QTextStream(file_impliedVol.data()));

					writeDate = QDate::currentDate();
				}

				if (!tempVolatilitysnapShots.isEmpty()) {
					for (auto& temp : tempVolatilitysnapShots)
					{
						(*txtOutput_snapShot) << temp;
					}

				}

				if (!tempVolatilityImpliedVols.isEmpty()) {
					for (auto& temp : tempVolatilityImpliedVols)
					{
						(*txtOutput_impliedVol) << temp;
					}
				}
			} 
		}
		WaitForSingleObject(_event_savefile, 1000);
	}

	CloseHandle(_event_savefile);
	_event_savefile = Q_NULLPTR;

}

void InstrumentDataModel::saveData()
{
	QTime currTime = QDateTime::currentDateTime().time();
	bool stockTradingFlag = true;
	bool futureTradingFlag = true;

	//股票时间
	int stockCurTime = QTime(9, 30).secsTo(currTime);
	//11:30~13:00
	if (currTime > QTime(13, 0)) stockCurTime -= 5400;
	if (currTime<QTime(9, 30) || (currTime>QTime(11, 30) && currTime<QTime(13, 0)) || currTime>QTime(15, 0))
		stockTradingFlag = false;

	//期货时间
	int futuresCurTime = QTime(9, 0).secsTo(currTime);
	//10:15~10:30
	if (currTime > QTime(10, 30)) futuresCurTime -= 900;
	//11:30~13:30
	if (currTime > QTime(13, 30)) futuresCurTime -= 7200;
	//15:00~21:00
	if (currTime > QTime(21, 0)) futuresCurTime -= 21600;
	//24:00之后的处理
	if (currTime < QTime(3, 0)) futuresCurTime += 86400;
	if (currTime < QTime(9, 0) || (currTime > QTime(10, 15) && currTime < QTime(10, 30)) || (currTime > QTime(11, 30) && currTime < QTime(13, 30))
		|| (currTime > QTime(15, 0) && currTime < QTime(21, 0)) || currTime > QTime(23, 0))
		futureTradingFlag = false;
 

	QString temp_snapShot;
	QString temp_impliedVol;
	QSharedPointer<QTextStream> tempOut_snapShot; 
	QSharedPointer<QTextStream> tempOut_impliedVol; 
	if (_writefile_flag && save_index%5 == 0 )
	{
		tempOut_snapShot = QSharedPointer<QTextStream>(new QTextStream(&temp_snapShot));
		tempOut_impliedVol = QSharedPointer<QTextStream>(new QTextStream(&temp_impliedVol));
	}
	++save_index;

	bool is_valid_time = false;
	for (auto &instrument : _data)
	{
		if (instrument->strike == 0)
			continue;

		if (instrument->tradingStatus == InstrumentTradingStatus::PreStart
			|| instrument->tradingStatus == InstrumentTradingStatus::MidBreak
			|| instrument->tradingStatus == InstrumentTradingStatus::Close)
			continue;

		if (instrument->theoreticalVolatility < EPSILON_FOR_EQUALITY_COMPARISON)
			continue;

		auto spot = InstrumentDataModel::getInstance().getInstrumentById(instrument->baseInstrumentId);
		if (!spot)
			continue;

		if (instrument->kind == CallPut::PUT)
			continue;

		if (instrument->theoreticalVolatility < EPSILON_FOR_EQUALITY_COMPARISON)
			continue;

		double time;
		if (instrument->exchangeId == ExchangeId::SSE || instrument->exchangeId == ExchangeId::SZSE || instrument->exchangeId == ExchangeId::CFFEX)
		{
			if (!stockTradingFlag)
				continue;
			time = stockCurTime;
		}
		else
		{
			if (!futureTradingFlag)
				continue;
			time = futuresCurTime;
		}
		if (!is_valid_time)
		{
			is_valid_time = true;
		}

		double strike = OptionPricingUtilities::getX(*instrument);

		_volatilitySnapShotCache[instrument->exchangeId][instrument->underlyingId][instrument->expiryDate.toString("yyyy-MM-dd")][strike] += QPointF(time, instrument->theoreticalVolatility);
		if (!instrument->isResponding && tempOut_snapShot)
		{
			(*tempOut_snapShot) << (int)instrument->exchangeId << "," << instrument->underlyingId << "," << instrument->expiryDate.toString("yyyy-MM-dd") << "," << strike << "," << time << "," << instrument->theoreticalVolatility << "\n";
		}
		
		// 参考VolatilityService::writeImpliedVolToDatabase [6/23/2020 liujl5]
		auto callInstrument = instrument;  
		if (auto putInstrument = callInstrument->pairPtr.lock())
		{
			double putBidImpliedVol = putInstrument->bidImpliedVolatility;
			double putAskImpliedVol = putInstrument->askImpliedVolatility;
			double callBidImpliedVol = callInstrument->bidImpliedVolatility;
			double callAskImpliedVol = callInstrument->askImpliedVolatility;
			vector<double> impliedVolVec{ callBidImpliedVol, callAskImpliedVol, putBidImpliedVol, putAskImpliedVol };
			std::sort(impliedVolVec.begin(), impliedVolVec.end());
			double bidImpliedVol = impliedVolVec[1];
			double askImpliedVol = impliedVolVec[2];
			double impliedVol = (bidImpliedVol + askImpliedVol) / 2;

// 			if ((qFuzzyIsNull(bidImpliedVol) && qFuzzyIsNull(askImpliedVol))
// 				|| (putInstrument->tradingStatus == InstrumentTradingStatus::SupervisedStop 
// 				|| callInstrument->tradingStatus == InstrumentTradingStatus::SupervisedStop))
// 			{
// // 					_redisClient.eval(_copySortedSetHeadScript, 2, { key, unixTimestamp }, {}, [](cpp_redis::reply &reply) {});
// // 					writedExpDateStrike.insert({ callInstrument.expDate, callInstrument.strike });
// 			}
// 			else if (putInstrument->tradingStatus != InstrumentTradingStatus::Trading || callInstrument->tradingStatus != InstrumentTradingStatus::Trading)
// 			{
// 				//_redisClient.discard([](cpp_redis::reply &reply){});
// 				//_redisClient.commit();
// 				//return;
// 			}
// 			else
			{ 
				_volatilityImpliedVolCache[instrument->exchangeId][instrument->underlyingId][instrument->expiryDate.toString("yyyy-MM-dd")][strike] += QPointF(time, impliedVol);
				if (!instrument->isResponding && tempOut_impliedVol)
				{
					(*tempOut_impliedVol) << (int)instrument->exchangeId << "," << instrument->underlyingId << "," << instrument->expiryDate.toString("yyyy-MM-dd") << "," << strike << "," << time << "," << impliedVol << "\n";
				} 
			}
		} 
		 
	}

	for (auto &expiry : _expiryData)
	{
		double time;
		if (expiry->exchangeId == ExchangeId::SSE || expiry->exchangeId == ExchangeId::SZSE || expiry->exchangeId == ExchangeId::CFFEX)
		{
			if (!stockTradingFlag)
				continue;
			time = stockCurTime;
		}
		else
		{
			if (!futureTradingFlag)
				continue;
			time = futuresCurTime;
		}

		if (!is_valid_time)
		{
			is_valid_time = true;
		}
		_baseOffsetSnapShotCache[expiry->exchangeId][expiry->underlyingId][expiry->expiryDate.toString("yyyy-MM-dd")] += QPointF(time, (double)expiry->impliedBaseOffset / DOUBLE_MULTIPLIER);
	}

	if (is_valid_time)
	{
		if (tempOut_snapShot)
		{
			QMutexLocker _loker(&_mutex_savefile);
			if (_volatilitysnapShots.size()<10
				&& _volatilityImpliedVols.size()<10)
			{
				_volatilitysnapShots << temp_snapShot;
				_volatilityImpliedVols << temp_impliedVol;
				SetEvent(_event_savefile); 
			}
		}
		emit timerVolatilityUpdated();
	}
}

bool InstrumentDataModel::setData(const QModelIndex &index, const QVariant &value, int role)
{
	if (!index.isValid())
		return false;
	if (index.data() == value && role == Qt::EditRole)
		return false;
	auto columnType = static_cast<InstrumentColumnHeader>(index.column());
	auto rowData = _data[index.row()];
	bool convertSuccess = true;
	int intValue = 0;
	double doubleValue = 0;
	unique_ptr<MapMessage> message(_session->createMapMessage());
	message->setByteProperty("Group", (int)MessageGroup::INSTRUMENT);
	message->setByteProperty("Type", ASYNC_UPDATE_INSTRUMENT);
	message->setString("inid", rowData->instrumentId.toStdString());

	switch (columnType)
	{
	case InstrumentColumnHeader::BID_SIDE_ALLOWED:
		intValue = value.toInt(&convertSuccess);
		if (!convertSuccess) return false;
		rowData->bidSideAllowed[_level] = intValue;
		message->setInt("bdal" + to_string(_level), rowData->bidSideAllowed[_level]);
		break;
	case InstrumentColumnHeader::BID_SIDE_TRADED:
		intValue = value.toInt(&convertSuccess);
		if (!convertSuccess) return false;
		rowData->bidSideTraded[_level] = intValue;
		message->setInt("bdtd" + to_string(_level), rowData->bidSideTraded[_level]);
		break;
	case InstrumentColumnHeader::BID_SIDE_TRADED_TO_CLEAR:
		intValue = value.toInt(&convertSuccess);
		if (!convertSuccess) return false;
		rowData->bidSideTradedToClear[_level] = intValue;
		message->setInt("bstc" + to_string(_level), rowData->bidSideTradedToClear[_level]);
		break;
	case InstrumentColumnHeader::ASK_SIDE_TRADED_TO_CLEAR:
		intValue = value.toInt(&convertSuccess);
		if (!convertSuccess) return false;
		rowData->askSideTradedToClear[_level] = intValue;
		message->setInt("astc" + to_string(_level), rowData->askSideTradedToClear[_level]);
		break;
	case InstrumentColumnHeader::ASK_SIDE_ALLOWED:
		intValue = value.toInt(&convertSuccess);
		if (!convertSuccess) return false;
		rowData->askSideAllowed[_level] = intValue;
		message->setInt("akal" + to_string(_level), rowData->askSideAllowed[_level]);
		break;
	case InstrumentColumnHeader::ASK_SIDE_TRADED:
		intValue = value.toInt(&convertSuccess);
		if (!convertSuccess) return false;
		rowData->askSideTraded[_level] = intValue;
		message->setInt("aktd" + to_string(_level), rowData->askSideTraded[_level]);
		break;
	case InstrumentColumnHeader::BID_SIDE_AUTO_CLEAR_ALLOWED:
		intValue = value.toInt(&convertSuccess);
		if (!convertSuccess) return false;
		rowData->bidSideTradesAutoClearAllowed[_level] = intValue;
		message->setInt("baca" + to_string(_level), rowData->bidSideTradesAutoClearAllowed[_level]);
		break;
	case InstrumentColumnHeader::ASK_SIDE_AUTO_CLEAR_ALLOWED:
		intValue = value.toInt(&convertSuccess);
		if (!convertSuccess) return false;
		rowData->askSideTradesAutoClearAllowed[_level] = intValue;
		message->setInt("aaca" + to_string(_level), rowData->askSideTradesAutoClearAllowed[_level]);
		break;
	case InstrumentColumnHeader::RETIRES:
		intValue = value.toInt(&convertSuccess);
		if (!convertSuccess) return false;
		rowData->retries[_level] = intValue;
		message->setInt("rtrs" + to_string(_level), rowData->retries[_level]);
		break;
	case InstrumentColumnHeader::MAX_RETIRES:
		intValue = value.toInt(&convertSuccess);
		if (!convertSuccess) return false;
		rowData->maxRetries[_level] = intValue;
		message->setInt("mart" + to_string(_level), rowData->maxRetries[_level]);
		break;
	case InstrumentColumnHeader::BID_TRADING_FLAG:
		intValue = value.toInt(&convertSuccess);
		if (!convertSuccess) return false;
		rowData->bidTradingFlag[_level] = intValue;
		message->setInt("btfl" + to_string(_level), rowData->bidTradingFlag[_level]);
		break;
	case InstrumentColumnHeader::ASK_TRADING_FLAG:
		intValue = value.toInt(&convertSuccess);
		if (!convertSuccess) return false;
		rowData->askTradingFlag[_level] = intValue;
		message->setInt("atfl" + to_string(_level), rowData->askTradingFlag[_level]);
		break;
	case InstrumentColumnHeader::LOTS:
		intValue = value.toInt(&convertSuccess);
		if (!convertSuccess) return false;
		rowData->lots[_level] = intValue;
		message->setInt("lots" + to_string(_level), rowData->lots[_level]);
		break;
	case InstrumentColumnHeader::SENSITIVITY:
		if (value.toDouble(&convertSuccess) * 1000 / 100 > 1000)
			return false;
		if (!convertSuccess) return false;
		rowData->sensitivity[_level] = round(value.toDouble(&convertSuccess) * 1000 / 100);
		message->setInt("sstv" + to_string(_level), rowData->sensitivity[_level]);
		break;
	case InstrumentColumnHeader::VOLATILITY_BID_SPREAD:
		doubleValue = value.toDouble(&convertSuccess);
		if (!convertSuccess) return false;
		rowData->volatilityBidSpread[_level] = round(doubleValue * DOUBLE_MULTIPLIER / 100);
		message->setInt("vobd" + to_string(_level), rowData->volatilityBidSpread[_level]);
		break;
	case InstrumentColumnHeader::VOLATILITY_ASK_SPREAD:
		doubleValue = value.toDouble(&convertSuccess);
		if (!convertSuccess) return false;
		rowData->volatilityAskSpread[_level] = round(doubleValue * DOUBLE_MULTIPLIER / 100);
		message->setInt("voak" + to_string(_level), rowData->volatilityAskSpread[_level]);
		break;
	case InstrumentColumnHeader::BASEBIDSPREAD:
		doubleValue = value.toDouble(&convertSuccess);
		if (!convertSuccess) return false;
		rowData->baseBidSpread[_level] = round(doubleValue * rowData->minTickMultiplier);
		message->setInt("bobd" + to_string(_level), rowData->baseBidSpread[_level]);
		break;
	case InstrumentColumnHeader::BASEASKSPREAD:
		doubleValue = value.toDouble(&convertSuccess);
		if (!convertSuccess) return false;
		rowData->baseAskSpread[_level] = round(doubleValue * rowData->minTickMultiplier);
		message->setInt("boak" + to_string(_level), rowData->baseAskSpread[_level]);
		break;
	case InstrumentColumnHeader::OFFSET_ADJUSTMENT:
		doubleValue = value.toDouble(&convertSuccess);
		if (!convertSuccess) return false;
		rowData->offsetAdjustment = round(doubleValue * rowData->minTickMultiplier);
		message->setInt("osad", rowData->offsetAdjustment);
		break;
	case InstrumentColumnHeader::VOLATILITY_ADJUSTMENT:
		doubleValue = value.toDouble(&convertSuccess);
		if (!convertSuccess) return false;
		rowData->volatilityAdjustment = round(doubleValue / 100 * DOUBLE_MULTIPLIER);
		message->setInt("voad", rowData->volatilityAdjustment);
		break;
	case InstrumentColumnHeader::BIDOFFSET:
		doubleValue = value.toDouble(&convertSuccess);
		if (!convertSuccess) return false;
		rowData->bidOffset = round(doubleValue * rowData->minTickMultiplier);
		message->setInt("oBid", rowData->bidOffset);
		break;
	case InstrumentColumnHeader::ASKOFFSET:
		doubleValue = value.toDouble(&convertSuccess);
		if (!convertSuccess) return false;
		rowData->askOffset = round(doubleValue * rowData->minTickMultiplier);
		message->setInt("oAsk", rowData->askOffset);
		break;
	case InstrumentColumnHeader::BASE_INSTRUMENT_ID:
		rowData->baseInstrumentId = value.toString();
		message->setString("biid", rowData->baseInstrumentId.toStdString()); 
		break;
	case InstrumentColumnHeader::OPTION_PRICING_MODEL:
		rowData->optionPricingModel = OptionPricingModelText.key(value.toString(), OptionPricingModel::Unknown);
		message->setByte("opmd", static_cast<unsigned char>(rowData->optionPricingModel));
		break;
	case InstrumentColumnHeader::IS_CONTINUOUS_BIDDING:
		rowData->isContinuousBidding = value.toBool();
		break;
	case InstrumentColumnHeader::YIELDCURVE_ID:
		intValue = value.toInt(&convertSuccess);
		if (!convertSuccess) return false;
		rowData->yieldcurveId = intValue;
		message->setInt("ycid", rowData->yieldcurveId);
		break;
	case InstrumentColumnHeader::BASE_INSTRUMENT_MULTIPLIER:
		intValue = value.toInt(&convertSuccess);
		if (!convertSuccess) return false;
		rowData->baseInstrumentMultiplier = intValue;
		message->setInt("binm", rowData->baseInstrumentMultiplier);
		break;
	case InstrumentColumnHeader::MIN_VOLUME:
		intValue = value.toInt(&convertSuccess);
		if (!convertSuccess) return false;
		rowData->minVolume = intValue;
		message->setInt("mivo", rowData->minVolume);
		break;
	case InstrumentColumnHeader::IS_RESPONDING:
		rowData->isResponding = value.toBool();
		message->setBoolean("ires", rowData->isResponding);
		break;
	case InstrumentColumnHeader::OBLIGATED_RESPONSE_SEC:
		intValue = value.toInt(&convertSuccess);
		if (!convertSuccess) return false;
		rowData->obligatedResponseSec = intValue;
		message->setLong("obrs", rowData->obligatedResponseSec);
		break;
	case InstrumentColumnHeader::MAX_RESPONSE_DELAY_SEC:
		intValue = value.toInt(&convertSuccess);
		if (!convertSuccess) return false;
		rowData->maxResponseDelaySec = intValue;
		message->setLong("mrds", rowData->maxResponseDelaySec);
		break;
	case InstrumentColumnHeader::MAX_TOTAL_CANCEL_COUNT:
		intValue = value.toInt(&convertSuccess);
		if (!convertSuccess) return false;
		rowData->maxTotalCancelCount = intValue;
		message->setInt("mtqc", rowData->maxTotalCancelCount);
		break;
	case InstrumentColumnHeader::UNDERLYING_ID:
		rowData->underlyingId = value.toString();
		message->setString("ulid", rowData->underlyingId.toStdString());
		break;
	case InstrumentColumnHeader::TARGET_POSITION:
		intValue = value.toInt(&convertSuccess);
		if (!convertSuccess) return false;
		rowData->targetPosition = intValue;
		message->setInt("tpos", rowData->targetPosition);
		break;
	case InstrumentColumnHeader::NET_VOLUME_TRADED:
		intValue = value.toInt(&convertSuccess);
		if (!convertSuccess) return false;
		rowData->netVolumeTraded = intValue;
		message->setInt("nvtd", rowData->netVolumeTraded);   
		break;
	default:
		break;
	}
	_producer->send(message.get());
	emit dataChanged(index, index);
	return true;
}

void InstrumentDataModel::onBaseInstrumentChanged() {
	if (baseInstrumentChangedList.empty()) {
		return;
	}
	baseInstrumentChangedList.clear();
	emit baseInstrumentTreeChanged();
}

void InstrumentDataModel::onRespondingChanged() {
	if (respondingChangedList.empty()) {
		return;
	}
	respondingChangedList.clear();
	emit respondingdChanged();

}

Qt::ItemFlags InstrumentDataModel::flags(const QModelIndex &index) const
{
	auto columnType = static_cast<InstrumentColumnHeader>(index.column());
	switch (columnType)
	{
	case InstrumentColumnHeader::BID_SIDE_ALLOWED://
	case InstrumentColumnHeader::BID_SIDE_TRADED://
	case InstrumentColumnHeader::ASK_SIDE_ALLOWED://
	case InstrumentColumnHeader::ASK_SIDE_TRADED://
	case InstrumentColumnHeader::BID_SIDE_AUTO_CLEAR_ALLOWED://
	case InstrumentColumnHeader::ASK_SIDE_AUTO_CLEAR_ALLOWED://
	case InstrumentColumnHeader::RETIRES:
	case InstrumentColumnHeader::MAX_RETIRES://==0改
	case InstrumentColumnHeader::BID_TRADING_FLAG://
	case InstrumentColumnHeader::ASK_TRADING_FLAG://
	case InstrumentColumnHeader::LOTS://
	case InstrumentColumnHeader::VOLATILITY_ADJUSTMENT://
	case InstrumentColumnHeader::SENSITIVITY://
	case InstrumentColumnHeader::VOLATILITY_BID_SPREAD://
	case InstrumentColumnHeader::VOLATILITY_ASK_SPREAD://
	case InstrumentColumnHeader::BASEBIDSPREAD://
	case InstrumentColumnHeader::BASEASKSPREAD://
	case InstrumentColumnHeader::BIDOFFSET://
	case InstrumentColumnHeader::ASKOFFSET://
	case InstrumentColumnHeader::OFFSET_ADJUSTMENT://
	case InstrumentColumnHeader::BASE_INSTRUMENT_ID://
	case InstrumentColumnHeader::UNDERLYING_ID://
	case InstrumentColumnHeader::OPTION_PRICING_MODEL://
	case InstrumentColumnHeader::IS_CONTINUOUS_BIDDING://
	case InstrumentColumnHeader::BASE_INSTRUMENT_MULTIPLIER:
	case InstrumentColumnHeader::YIELDCURVE_ID://
	case InstrumentColumnHeader::MIN_VOLUME://
	case InstrumentColumnHeader::IS_RESPONDING://
	case InstrumentColumnHeader::OBLIGATED_RESPONSE_SEC://
	case InstrumentColumnHeader::MAX_RESPONSE_DELAY_SEC://
	case InstrumentColumnHeader::TOTAL_CANCEL_COUNT:
	case InstrumentColumnHeader::MAX_TOTAL_CANCEL_COUNT:
	case InstrumentColumnHeader::TARGET_POSITION:
	case InstrumentColumnHeader::NET_VOLUME_TRADED:
		return QAbstractTableModel::flags(index) | Qt::ItemIsEditable;
		break;
	case InstrumentColumnHeader::MID_SEPERATOR:
	case InstrumentColumnHeader::INSTRUMENT_TYPE:
	case InstrumentColumnHeader::CONSOLIDATOR_TYPE:
	case InstrumentColumnHeader::CHILD_INSTRUMENT_IDS:
	case InstrumentColumnHeader::CURVE_ID:
	case InstrumentColumnHeader::THETA:
	case InstrumentColumnHeader::VEGA:
	case InstrumentColumnHeader::GAMMA:
	case InstrumentColumnHeader::DELTA:
	case InstrumentColumnHeader::ERROR_ID:
	case InstrumentColumnHeader::ASK_ORDER_ID:
	case InstrumentColumnHeader::BID_ORDER_ID:
	case InstrumentColumnHeader::TRADING_STATUS:
	case InstrumentColumnHeader::ASK_STATUS:
	case InstrumentColumnHeader::BID_STATUS:
	case InstrumentColumnHeader::OWN_ASK_PRICE1:
	case InstrumentColumnHeader::OWN_ASK_VOLUME1:
	case InstrumentColumnHeader::OWN_BID_PRICE1:
	case InstrumentColumnHeader::OWN_BID_VOLUME1:
	//case InstrumentColumnHeader::THEORETICAL_PRICE:
	case InstrumentColumnHeader::STRIKE:
	case InstrumentColumnHeader::EXPIRY_DATE:
	case InstrumentColumnHeader::CALL_PUT:
	case InstrumentColumnHeader::UPDATE_TIME:
	case InstrumentColumnHeader::MULTIPLIER:
	case InstrumentColumnHeader::EXCHANGE_ID:
	case InstrumentColumnHeader::PAIR_INDEX:
	case InstrumentColumnHeader::BEST_ASK:
	case InstrumentColumnHeader::BEST_BID:
	case InstrumentColumnHeader::UPPER_LIMIT:
	case InstrumentColumnHeader::LOWER_LIMIT:
	case InstrumentColumnHeader::PRE_SETTLE_PRICE:
	case InstrumentColumnHeader::THEORETICAL_BID_PRICE:
	case InstrumentColumnHeader::THEORETICAL_ASK_PRICE:
	case InstrumentColumnHeader::PANIC_MODE_MULTIPLIER:
	case InstrumentColumnHeader::SPREAD_MANUAL_MULTIPLIER:
	case InstrumentColumnHeader::BASE_OFFSET:
	case InstrumentColumnHeader::VOL_OFFSET:
	case InstrumentColumnHeader::LAST_PRICE_ON_MARKET:
	//case InstrumentColumnHeader::LONG_POSITION:
	//case InstrumentColumnHeader::SHORT_POSITION:
		return QAbstractTableModel::flags(index) ^ Qt::ItemIsSelectable;
	default:
		break;
	}
	return QAbstractTableModel::flags(index);
}

void InstrumentDataModel::downloadInstruments(PlatformId platformId_, ExchangeId exchangeId_, QString const& underlyingId_)
{
	unique_ptr<MapMessage> message(_session->createMapMessage());
	message->setByteProperty("Group", (int)MessageGroup::INSTRUMENT);
	message->setByteProperty("Type", DOWNLOAD_INSTRUMENT_BY_CONDITION);
	message->setByte("plid", static_cast<unsigned char>(platformId_));
	message->setByte("exid", static_cast<unsigned char>(exchangeId_));
	message->setString("ulid", underlyingId_.toStdString());
	_producer->send(message.get());
}

void InstrumentDataModel::deleteInstruments(QVector<QString> const& instrumentIds_)
{
	if (!instrumentIds_.isEmpty())
	{
		unique_ptr<MapMessage> message(_session->createMapMessage());
		message->setByteProperty("Group", (int)MessageGroup::INSTRUMENT);
		message->setByteProperty("Type", DELETE_INSTRUMENT_BY_CONDITION);
		int count = 0;
		for (auto const& instrumentId : instrumentIds_)
		{
			message->setString(to_string(count++), instrumentId.toStdString());
		}
		_producer->send(message.get());
	}
}


void InstrumentDataModel::addInstrument(std::shared_ptr<InstrumentData> instrument_)
{
	if (!instrument_) return;
	unique_ptr<MapMessage> message(_session->createMapMessage());
	message->setByteProperty("Group", (int)MessageGroup::INSTRUMENT);
	message->setByteProperty("Type", ADD_INSTRUMENT);
	message->setString("inid", instrument_->instrumentId.toStdString());
	message->setString("ulid", instrument_->underlyingId.toStdString());
	message->setByte("exid", static_cast<unsigned char>(instrument_->exchangeId));
	message->setLong("expd", dateToLong(instrument_->expiryDate));
	message->setDouble("mitk", instrument_->mintick);
	message->setByte("intp", static_cast<unsigned char>(instrument_->instrumentType));
	message->setByte("cstp", static_cast<unsigned char>(instrument_->consolidatorType));
	message->setString("ciid", instrument_->childInstrumentIds.join(INNER_LEVEL_1_DELIMINATOR).toStdString());
	_producer->send(message.get());
}
void InstrumentDataModel::updateNewInstrumentLinear(std::shared_ptr<InstrumentData> instrument_, std::shared_ptr<InstrumentData> linear_) {

	unique_ptr<MapMessage> message(_session->createMapMessage());
	message->setByteProperty("Group", (int)MessageGroup::INSTRUMENT);
	message->setByteProperty("Type", ASYNC_UPDATE_INSTRUMENT);
	message->setString("inid", instrument_->instrumentId.toStdString());
	 
	//InstrumentColumnHeader::BID_SIDE_ALLOWED://
	if (instrument_->bidSideAllowed[_level] != linear_->bidSideAllowed[_level])
	{
		message->setInt("bdal" + to_string(_level), linear_->bidSideAllowed[_level]);
	}

	//InstrumentColumnHeader::BID_SIDE_TRADED:
	if (instrument_->bidSideTraded[_level] != linear_->bidSideTraded[_level])
	{
		message->setInt("bdtd" + to_string(_level), linear_->bidSideTraded[_level]);		
	}

	//InstrumentColumnHeader::ASK_SIDE_ALLOWED:
	if (instrument_->askSideAllowed[_level] != linear_->askSideAllowed[_level])
	{
		message->setInt("akal" + to_string(_level), linear_->askSideAllowed[_level]);

	}

	//InstrumentColumnHeader::ASK_SIDE_TRADED:
	if (instrument_->askSideTraded[_level] != linear_->askSideTraded[_level])
	{
		message->setInt("astc" + to_string(_level), linear_->askSideTradedToClear[_level]);
	}

	//InstrumentColumnHeader::BID_SIDE_AUTO_CLEAR_ALLOWED:
	if (instrument_->bidSideTradesAutoClearAllowed[_level] != linear_->bidSideTradesAutoClearAllowed[_level])
	{
		message->setInt("baca" + to_string(_level), linear_->bidSideTradesAutoClearAllowed[_level]);

	}
	//InstrumentColumnHeader::ASK_SIDE_AUTO_CLEAR_ALLOWED:
	if (instrument_->askSideTradesAutoClearAllowed[_level] != linear_->askSideTradesAutoClearAllowed[_level])
	{
		message->setInt("aaca" + to_string(_level), linear_->askSideTradesAutoClearAllowed[_level]);
	}
	
	//InstrumentColumnHeader::MAX_RETIRES:
	if (instrument_->maxRetries[_level] != linear_->maxRetries[_level])
	{
		message->setInt("mart" + to_string(_level), linear_->maxRetries[_level]);
	}

	//InstrumentColumnHeader::BID_TRADING_FLAG:
	if (instrument_->bidTradingFlag[_level] != linear_->bidTradingFlag[_level])
	{
		message->setInt("btfl" + to_string(_level), linear_->bidTradingFlag[_level]);

	}

	//InstrumentColumnHeader::ASK_TRADING_FLAG:
	if (instrument_->askTradingFlag[_level] != linear_->askTradingFlag[_level])
	{
		message->setInt("atfl" + to_string(_level), linear_->askTradingFlag[_level]);

	}

	//InstrumentColumnHeader::LOTS:
	if (instrument_->lots[_level] != linear_->lots[_level])
	{
		message->setInt("lots" + to_string(_level), linear_->lots[_level]);

	}

	//InstrumentColumnHeader::VOLATILITY_ADJUSTMENT:
	if (instrument_->volatilityAdjustment != linear_->volatilityAdjustment)
	{
		message->setInt("voad", linear_->volatilityAdjustment);
	}

	//InstrumentColumnHeader::SENSITIVITY:
	if (instrument_->sensitivity[_level] != linear_->sensitivity[_level])
	{
		message->setInt("sstv" + to_string(_level), linear_->sensitivity[_level]);
	}

	//InstrumentColumnHeader::VOLATILITY_BID_SPREAD:
	if (instrument_->volatilityBidSpread[_level] != linear_->volatilityBidSpread[_level])
	{
		message->setInt("vobd" + to_string(_level), linear_->volatilityBidSpread[_level]);

	}

	//InstrumentColumnHeader::VOLATILITY_ASK_SPREAD:
	if (instrument_->volatilityAskSpread[_level] != linear_->volatilityAskSpread[_level])
	{
		message->setInt("voak" + to_string(_level), linear_->volatilityAskSpread[_level]);

	}

	//InstrumentColumnHeader::BASEBIDSPREAD:
	if (instrument_->baseBidSpread[_level] != linear_->baseBidSpread[_level])
	{
		message->setInt("bobd" + to_string(_level), linear_->baseBidSpread[_level]);

	}

	//InstrumentColumnHeader::BASEASKSPREAD:
	if (instrument_->baseAskSpread[_level] != linear_->baseAskSpread[_level])
	{
		message->setInt("boak" + to_string(_level), linear_->baseAskSpread[_level]);

	}

	//InstrumentColumnHeader::BIDOFFSET:
	if (instrument_->bidOffset != linear_->bidOffset)
	{
		message->setInt("oBid", linear_->bidOffset);

	}

	//InstrumentColumnHeader::ASKOFFSET:
	if (instrument_->askOffset != linear_->askOffset)
	{
		message->setInt("oAsk", linear_->askOffset);

	}

	//InstrumentColumnHeader::OFFSET_ADJUSTMENT:
	if (instrument_->offsetAdjustment != linear_->offsetAdjustment)
	{
		message->setInt("osad", linear_->offsetAdjustment);

	}

	//InstrumentColumnHeader::BASE_INSTRUMENT_ID:
	if (instrument_->baseInstrumentId != linear_->baseInstrumentId)
	{
		message->setString("biid", linear_->baseInstrumentId.toStdString());
	}

	//InstrumentColumnHeader::UNDERLYING_ID:
	if (instrument_->underlyingId != linear_->underlyingId)
	{
		message->setString("ulid", linear_->underlyingId.toStdString());
	}

	//InstrumentColumnHeader::OPTION_PRICING_MODEL:
	if (instrument_->optionPricingModel != linear_->optionPricingModel)
	{
		message->setByte("opmd", static_cast<unsigned char>(linear_->optionPricingModel));
	}

	//InstrumentColumnHeader::IS_CONTINUOUS_BIDDING:
	if (instrument_->isContinuousBidding != linear_->isContinuousBidding)
	{
		instrument_->isContinuousBidding = linear_->isContinuousBidding;
		auto column = static_cast<int>(InstrumentColumnHeader::IS_CONTINUOUS_BIDDING);
		auto curIndex = index(instrument_->instrumentIndex, column);
		emit dataChanged(curIndex, curIndex, { Qt::DisplayRole, Qt::BackgroundColorRole });
	}

	//InstrumentColumnHeader::YIELDCURVE_ID:
	if (instrument_->yieldcurveId != linear_->yieldcurveId)
	{
		message->setInt("ycid", linear_->yieldcurveId);
	}

	//InstrumentColumnHeader::MIN_VOLUME:
	if (instrument_->minVolume != linear_->minVolume)
	{
		message->setInt("mivo", linear_->minVolume);
	}

	//InstrumentColumnHeader::IS_RESPONDING:
	if (instrument_->isResponding != linear_->isResponding)
	{
		message->setBoolean("ires", linear_->isResponding);
	}

	//InstrumentColumnHeader::OBLIGATED_RESPONSE_SEC:
	if (instrument_->obligatedResponseSec != linear_->obligatedResponseSec)
	{
		message->setLong("obrs", linear_->obligatedResponseSec);
	}

	//InstrumentColumnHeader::MAX_RESPONSE_DELAY_SEC:
	if (instrument_->maxResponseDelaySec != linear_->maxResponseDelaySec)
	{
		message->setLong("mrds", linear_->maxResponseDelaySec);
	}



	_producer->send(message.get());
}
void InstrumentDataModel::updateInstrument(std::shared_ptr<InstrumentData> pNewInstrument_)
{
	auto pOldInstrument = _dataMap[pNewInstrument_->instrumentId];
	assert(pOldInstrument);
	unique_ptr<MapMessage> message(_session->createMapMessage());
	message->setByteProperty("Group", (int)MessageGroup::INSTRUMENT);
	message->setByteProperty("Type", ASYNC_UPDATE_INSTRUMENT);
	message->setString("inid", pNewInstrument_->instrumentId.toStdString());
	if (pNewInstrument_->mintick != pOldInstrument->mintick)
	{
		message->setDouble("mitk", pNewInstrument_->mintick);
	}
	if (pNewInstrument_->childInstrumentIds != pOldInstrument->childInstrumentIds)
	{
		message->setString("ciid", pNewInstrument_->childInstrumentIds.join(INNER_LEVEL_1_DELIMINATOR).toStdString());
	}
	_producer->send(message.get());
}

void InstrumentDataModel::updateExpiry(ExpiryData& newExpiry_)
{
	QString expiryKey = ExchangeIdText[newExpiry_.exchangeId] + "-" + newExpiry_.underlyingId + "-" + newExpiry_.expiryDate.toString("yyyyMMdd");
	auto oldExpiry = _expiryDataMap[expiryKey];
	assert(oldExpiry);
	unique_ptr<MapMessage> message(_session->createMapMessage());
	message->setByteProperty("Group", (int)MessageGroup::INSTRUMENT);
	message->setByteProperty("Type", ASYNC_UPDATE_EXPIRY);
	message->setByte("exid", static_cast<unsigned char>(newExpiry_.exchangeId));
	message->setString("ulid", newExpiry_.underlyingId.toStdString());
	message->setLong("expd", dateToLong(newExpiry_.expiryDate));
	if (newExpiry_.baseOffset != oldExpiry->baseOffset)
	{
		message->setInt("bost", newExpiry_.baseOffset);
	}
	if (newExpiry_.volOffset != oldExpiry->volOffset)
	{
		message->setInt("vost", newExpiry_.volOffset);
	}
	if (newExpiry_.panicModeMultiplier != oldExpiry->panicModeMultiplier)
	{
		message->setInt("pmdm", newExpiry_.panicModeMultiplier);
	}
	if (newExpiry_.spreadManualMultiplier != oldExpiry->spreadManualMultiplier)
	{
		message->setInt("smmt", newExpiry_.spreadManualMultiplier);
	}
	_producer->send(message.get());
}

void InstrumentDataModel::onExpiryDataGet(std::shared_ptr<ExpiryData> expiryData_, bool initialFlag_)
{
	QString expiryKey = ExchangeIdText[expiryData_->exchangeId] + "-" + expiryData_->underlyingId + "-" + expiryData_->expiryDate.toString("yyyyMMdd");
	if (_expiryDataMap.find(expiryKey) != _expiryDataMap.end())
	{
		QMessageBox::warning(0, "重复期限！", QString("出现重复期限:") + expiryKey, QMessageBox::Ok);
		return;
	}
	_expiryData.push_back(expiryData_);
	_expiryDataMap[expiryKey] = expiryData_;
	if (!initialFlag_)
	{
		emit expiryDataChanged();
	}
}

void InstrumentDataModel::onDataGet(shared_ptr<InstrumentData> instrumentData_)
{
	if (_dataMap.find(instrumentData_->instrumentId) != _dataMap.end())
	{
		return;
	}
	beginInsertRows(QModelIndex(), _data.size(), _data.size());
	_data.push_back(instrumentData_);
	instrumentData_->instrumentIndex = _data.size() - 1;
	instrumentData_->pBaseInstrument = getInstrumentById(instrumentData_->baseInstrumentId);
	instrumentData_->pExpiryData = _expiryData[0];

	_dataMap[instrumentData_->instrumentId] = instrumentData_;

	instrumentData_->pMarketDataColorHandler->bidPriceColor = getBackgroundColorByColumn(static_cast<int>(InstrumentColumnHeader::MARKET_BID_PRICE));
	instrumentData_->pMarketDataColorHandler->askPriceColor = getBackgroundColorByColumn(static_cast<int>(InstrumentColumnHeader::MARKET_ASK_PRICE));
	instrumentData_->pMarketDataColorHandler->bidVolumeColor = getBackgroundColorByColumn(static_cast<int>(InstrumentColumnHeader::MARKET_BID_VOLUME));
	instrumentData_->pMarketDataColorHandler->askVolumeColor = getBackgroundColorByColumn(static_cast<int>(InstrumentColumnHeader::MARKET_ASK_VOLUME));

	instrumentData_->pMarketDataColorHandler->bidPrice2Color = getBackgroundColorByColumn(static_cast<int>(InstrumentColumnHeader::MARKET_BID_PRICE2));
	instrumentData_->pMarketDataColorHandler->askPrice2Color = getBackgroundColorByColumn(static_cast<int>(InstrumentColumnHeader::MARKET_ASK_PRICE2));
	instrumentData_->pMarketDataColorHandler->bidVolume2Color = getBackgroundColorByColumn(static_cast<int>(InstrumentColumnHeader::MARKET_BID_VOLUME2));
	instrumentData_->pMarketDataColorHandler->askVolume2Color = getBackgroundColorByColumn(static_cast<int>(InstrumentColumnHeader::MARKET_ASK_VOLUME2));

	instrumentData_->pMarketDataColorHandler->bidPrice3Color = getBackgroundColorByColumn(static_cast<int>(InstrumentColumnHeader::MARKET_BID_PRICE3));
	instrumentData_->pMarketDataColorHandler->askPrice3Color = getBackgroundColorByColumn(static_cast<int>(InstrumentColumnHeader::MARKET_ASK_PRICE3));
	instrumentData_->pMarketDataColorHandler->bidVolume3Color = getBackgroundColorByColumn(static_cast<int>(InstrumentColumnHeader::MARKET_BID_VOLUME3));
	instrumentData_->pMarketDataColorHandler->askVolume3Color = getBackgroundColorByColumn(static_cast<int>(InstrumentColumnHeader::MARKET_ASK_VOLUME3));

	instrumentData_->pMarketDataColorHandler->bidPrice4Color = getBackgroundColorByColumn(static_cast<int>(InstrumentColumnHeader::MARKET_BID_PRICE4));
	instrumentData_->pMarketDataColorHandler->askPrice4Color = getBackgroundColorByColumn(static_cast<int>(InstrumentColumnHeader::MARKET_ASK_PRICE4));
	instrumentData_->pMarketDataColorHandler->bidVolume4Color = getBackgroundColorByColumn(static_cast<int>(InstrumentColumnHeader::MARKET_BID_VOLUME4));
	instrumentData_->pMarketDataColorHandler->askVolume4Color = getBackgroundColorByColumn(static_cast<int>(InstrumentColumnHeader::MARKET_ASK_VOLUME4));

	instrumentData_->pMarketDataColorHandler->bidPrice5Color = getBackgroundColorByColumn(static_cast<int>(InstrumentColumnHeader::MARKET_BID_PRICE5));
	instrumentData_->pMarketDataColorHandler->askPrice5Color = getBackgroundColorByColumn(static_cast<int>(InstrumentColumnHeader::MARKET_ASK_PRICE5));
	instrumentData_->pMarketDataColorHandler->bidVolume5Color = getBackgroundColorByColumn(static_cast<int>(InstrumentColumnHeader::MARKET_BID_VOLUME5));
	instrumentData_->pMarketDataColorHandler->askVolume5Color = getBackgroundColorByColumn(static_cast<int>(InstrumentColumnHeader::MARKET_ASK_VOLUME5));

	instrumentData_->pMarketDataColorHandler->marketVolumeColor = getBackgroundColorByColumn(static_cast<int>(InstrumentColumnHeader::MARKET_VOLUME));
	connect(instrumentData_->pMarketDataColorHandler->bidPriceTimer, &QTimer::timeout,
		[this, instrumentData_]()
		{
			auto modelIndex = index(instrumentData_->instrumentIndex, static_cast<int>(InstrumentColumnHeader::MARKET_BID_PRICE));
			instrumentData_->pMarketDataColorHandler->bidPriceColor = getBackgroundColorByColumn(static_cast<int>(InstrumentColumnHeader::MARKET_BID_PRICE));
			emit dataChanged(modelIndex, modelIndex, { Qt::BackgroundColorRole });
		});
	connect(instrumentData_->pMarketDataColorHandler->askPriceTimer, &QTimer::timeout,
		[this, instrumentData_]()
		{
			auto modelIndex = index(instrumentData_->instrumentIndex, static_cast<int>(InstrumentColumnHeader::MARKET_ASK_PRICE));
			instrumentData_->pMarketDataColorHandler->askPriceColor = getBackgroundColorByColumn(static_cast<int>(InstrumentColumnHeader::MARKET_ASK_PRICE));
			emit dataChanged(modelIndex, modelIndex, { Qt::BackgroundColorRole });
		});
	connect(instrumentData_->pMarketDataColorHandler->bidVolumeTimer, &QTimer::timeout,
		[this, instrumentData_]()
		{
			auto modelIndex = index(instrumentData_->instrumentIndex, static_cast<int>(InstrumentColumnHeader::MARKET_BID_VOLUME));
			instrumentData_->pMarketDataColorHandler->bidVolumeColor = getBackgroundColorByColumn(static_cast<int>(InstrumentColumnHeader::MARKET_BID_VOLUME));
			emit dataChanged(modelIndex, modelIndex, { Qt::BackgroundColorRole });
		});
	connect(instrumentData_->pMarketDataColorHandler->askVolumeTimer, &QTimer::timeout,
		[this, instrumentData_]()
		{
			auto modelIndex = index(instrumentData_->instrumentIndex, static_cast<int>(InstrumentColumnHeader::MARKET_ASK_VOLUME));
			instrumentData_->pMarketDataColorHandler->askVolumeColor = getBackgroundColorByColumn(static_cast<int>(InstrumentColumnHeader::MARKET_ASK_VOLUME));
			emit dataChanged(modelIndex, modelIndex, { Qt::BackgroundColorRole });
		});

	connect(instrumentData_->pMarketDataColorHandler->bidPrice2Timer, &QTimer::timeout,
		[this, instrumentData_]()
	{
		auto modelIndex = index(instrumentData_->instrumentIndex, static_cast<int>(InstrumentColumnHeader::MARKET_BID_PRICE2));
		instrumentData_->pMarketDataColorHandler->bidPrice2Color = getBackgroundColorByColumn(static_cast<int>(InstrumentColumnHeader::MARKET_BID_PRICE2));
		emit dataChanged(modelIndex, modelIndex, { Qt::BackgroundColorRole });
	});
	connect(instrumentData_->pMarketDataColorHandler->askPrice2Timer, &QTimer::timeout,
		[this, instrumentData_]()
	{
		auto modelIndex = index(instrumentData_->instrumentIndex, static_cast<int>(InstrumentColumnHeader::MARKET_ASK_PRICE2));
		instrumentData_->pMarketDataColorHandler->askPrice2Color = getBackgroundColorByColumn(static_cast<int>(InstrumentColumnHeader::MARKET_ASK_PRICE2));
		emit dataChanged(modelIndex, modelIndex, { Qt::BackgroundColorRole });
	});
	connect(instrumentData_->pMarketDataColorHandler->bidVolume2Timer, &QTimer::timeout,
		[this, instrumentData_]()
	{
		auto modelIndex = index(instrumentData_->instrumentIndex, static_cast<int>(InstrumentColumnHeader::MARKET_BID_VOLUME2));
		instrumentData_->pMarketDataColorHandler->bidVolume2Color = getBackgroundColorByColumn(static_cast<int>(InstrumentColumnHeader::MARKET_BID_VOLUME2));
		emit dataChanged(modelIndex, modelIndex, { Qt::BackgroundColorRole });
	});
	connect(instrumentData_->pMarketDataColorHandler->askVolume2Timer, &QTimer::timeout,
		[this, instrumentData_]()
	{
		auto modelIndex = index(instrumentData_->instrumentIndex, static_cast<int>(InstrumentColumnHeader::MARKET_ASK_VOLUME2));
		instrumentData_->pMarketDataColorHandler->askVolume2Color = getBackgroundColorByColumn(static_cast<int>(InstrumentColumnHeader::MARKET_ASK_VOLUME2));
		emit dataChanged(modelIndex, modelIndex, { Qt::BackgroundColorRole });
	});

	connect(instrumentData_->pMarketDataColorHandler->bidPrice3Timer, &QTimer::timeout,
		[this, instrumentData_]()
	{
		auto modelIndex = index(instrumentData_->instrumentIndex, static_cast<int>(InstrumentColumnHeader::MARKET_BID_PRICE3));
		instrumentData_->pMarketDataColorHandler->bidPrice3Color = getBackgroundColorByColumn(static_cast<int>(InstrumentColumnHeader::MARKET_BID_PRICE3));
		emit dataChanged(modelIndex, modelIndex, { Qt::BackgroundColorRole });
	});
	connect(instrumentData_->pMarketDataColorHandler->askPrice3Timer, &QTimer::timeout,
		[this, instrumentData_]()
	{
		auto modelIndex = index(instrumentData_->instrumentIndex, static_cast<int>(InstrumentColumnHeader::MARKET_ASK_PRICE3));
		instrumentData_->pMarketDataColorHandler->askPrice3Color = getBackgroundColorByColumn(static_cast<int>(InstrumentColumnHeader::MARKET_ASK_PRICE3));
		emit dataChanged(modelIndex, modelIndex, { Qt::BackgroundColorRole });
	});
	connect(instrumentData_->pMarketDataColorHandler->bidVolume3Timer, &QTimer::timeout,
		[this, instrumentData_]()
	{
		auto modelIndex = index(instrumentData_->instrumentIndex, static_cast<int>(InstrumentColumnHeader::MARKET_BID_VOLUME3));
		instrumentData_->pMarketDataColorHandler->bidVolume3Color = getBackgroundColorByColumn(static_cast<int>(InstrumentColumnHeader::MARKET_BID_VOLUME3));
		emit dataChanged(modelIndex, modelIndex, { Qt::BackgroundColorRole });
	});
	connect(instrumentData_->pMarketDataColorHandler->askVolume3Timer, &QTimer::timeout,
		[this, instrumentData_]()
	{
		auto modelIndex = index(instrumentData_->instrumentIndex, static_cast<int>(InstrumentColumnHeader::MARKET_ASK_VOLUME3));
		instrumentData_->pMarketDataColorHandler->askVolume3Color = getBackgroundColorByColumn(static_cast<int>(InstrumentColumnHeader::MARKET_ASK_VOLUME3));
		emit dataChanged(modelIndex, modelIndex, { Qt::BackgroundColorRole });
	});

	connect(instrumentData_->pMarketDataColorHandler->bidPrice4Timer, &QTimer::timeout,
		[this, instrumentData_]()
	{
		auto modelIndex = index(instrumentData_->instrumentIndex, static_cast<int>(InstrumentColumnHeader::MARKET_BID_PRICE4));
		instrumentData_->pMarketDataColorHandler->bidPrice4Color = getBackgroundColorByColumn(static_cast<int>(InstrumentColumnHeader::MARKET_BID_PRICE4));
		emit dataChanged(modelIndex, modelIndex, { Qt::BackgroundColorRole });
	});
	connect(instrumentData_->pMarketDataColorHandler->askPrice4Timer, &QTimer::timeout,
		[this, instrumentData_]()
	{
		auto modelIndex = index(instrumentData_->instrumentIndex, static_cast<int>(InstrumentColumnHeader::MARKET_ASK_PRICE4));
		instrumentData_->pMarketDataColorHandler->askPrice4Color = getBackgroundColorByColumn(static_cast<int>(InstrumentColumnHeader::MARKET_ASK_PRICE4));
		emit dataChanged(modelIndex, modelIndex, { Qt::BackgroundColorRole });
	});
	connect(instrumentData_->pMarketDataColorHandler->bidVolume4Timer, &QTimer::timeout,
		[this, instrumentData_]()
	{
		auto modelIndex = index(instrumentData_->instrumentIndex, static_cast<int>(InstrumentColumnHeader::MARKET_BID_VOLUME4));
		instrumentData_->pMarketDataColorHandler->bidVolume4Color = getBackgroundColorByColumn(static_cast<int>(InstrumentColumnHeader::MARKET_BID_VOLUME4));
		emit dataChanged(modelIndex, modelIndex, { Qt::BackgroundColorRole });
	});
	connect(instrumentData_->pMarketDataColorHandler->askVolume4Timer, &QTimer::timeout,
		[this, instrumentData_]()
	{
		auto modelIndex = index(instrumentData_->instrumentIndex, static_cast<int>(InstrumentColumnHeader::MARKET_ASK_VOLUME4));
		instrumentData_->pMarketDataColorHandler->askVolume4Color = getBackgroundColorByColumn(static_cast<int>(InstrumentColumnHeader::MARKET_ASK_VOLUME4));
		emit dataChanged(modelIndex, modelIndex, { Qt::BackgroundColorRole });
	});

	connect(instrumentData_->pMarketDataColorHandler->bidPrice5Timer, &QTimer::timeout,
		[this, instrumentData_]()
	{
		auto modelIndex = index(instrumentData_->instrumentIndex, static_cast<int>(InstrumentColumnHeader::MARKET_BID_PRICE5));
		instrumentData_->pMarketDataColorHandler->bidPrice5Color = getBackgroundColorByColumn(static_cast<int>(InstrumentColumnHeader::MARKET_BID_PRICE5));
		emit dataChanged(modelIndex, modelIndex, { Qt::BackgroundColorRole });
	});
	connect(instrumentData_->pMarketDataColorHandler->askPrice5Timer, &QTimer::timeout,
		[this, instrumentData_]()
	{
		auto modelIndex = index(instrumentData_->instrumentIndex, static_cast<int>(InstrumentColumnHeader::MARKET_ASK_PRICE5));
		instrumentData_->pMarketDataColorHandler->askPrice5Color = getBackgroundColorByColumn(static_cast<int>(InstrumentColumnHeader::MARKET_ASK_PRICE5));
		emit dataChanged(modelIndex, modelIndex, { Qt::BackgroundColorRole });
	});
	connect(instrumentData_->pMarketDataColorHandler->bidVolume5Timer, &QTimer::timeout,
		[this, instrumentData_]()
	{
		auto modelIndex = index(instrumentData_->instrumentIndex, static_cast<int>(InstrumentColumnHeader::MARKET_BID_VOLUME5));
		instrumentData_->pMarketDataColorHandler->bidVolume5Color = getBackgroundColorByColumn(static_cast<int>(InstrumentColumnHeader::MARKET_BID_VOLUME5));
		emit dataChanged(modelIndex, modelIndex, { Qt::BackgroundColorRole });
	});
	connect(instrumentData_->pMarketDataColorHandler->askVolume5Timer, &QTimer::timeout,
		[this, instrumentData_]()
	{
		auto modelIndex = index(instrumentData_->instrumentIndex, static_cast<int>(InstrumentColumnHeader::MARKET_ASK_VOLUME5));
		instrumentData_->pMarketDataColorHandler->askVolume5Color = getBackgroundColorByColumn(static_cast<int>(InstrumentColumnHeader::MARKET_ASK_VOLUME5));
		emit dataChanged(modelIndex, modelIndex, { Qt::BackgroundColorRole });
	});

	connect(instrumentData_->pMarketDataColorHandler->marketVolumeTimer, &QTimer::timeout,
		[this, instrumentData_]()
	{
		auto modelIndex = index(instrumentData_->instrumentIndex, static_cast<int>(InstrumentColumnHeader::MARKET_VOLUME));
		instrumentData_->pMarketDataColorHandler->marketVolumeColor = getBackgroundColorByColumn(static_cast<int>(InstrumentColumnHeader::MARKET_VOLUME));
		emit dataChanged(modelIndex, modelIndex, { Qt::BackgroundColorRole });
	});

	if (instrumentData_->strike != 0)
	{
		auto &instrumentForStrike = _optionTreeMap[instrumentData_->exchangeId][instrumentData_->underlyingId][instrumentData_->expiryDate][instrumentData_->strike][instrumentData_->multiplier];
		if (instrumentData_->kind == CallPut::CALL)
			instrumentForStrike.first = instrumentData_;
		else
			instrumentForStrike.second = instrumentData_;
		if (instrumentForStrike.first) instrumentForStrike.first->pairPtr = instrumentForStrike.second;
		if (instrumentForStrike.second) instrumentForStrike.second->pairPtr = instrumentForStrike.first;
	}
	else if(instrumentData_->instrumentType == InstrumentType::Futures)
	{
		_futureTreeMap[instrumentData_->exchangeId][instrumentData_->underlyingId][instrumentData_->expiryDate] = instrumentData_;
	}
	endInsertRows();
	AbnormalNoticeDataModel::getInstance().initIns(instrumentData_->instrumentId);
}

void InstrumentDataModel::onExpiryUpdate(std::shared_ptr<cms::MapMessage> expiryDataMap_)
{
	if (!_isDataInitialized)
		return;
	auto exchangeId = static_cast<ExchangeId>(expiryDataMap_->getByte("exid"));
	auto underlyingId = QString::fromStdString(expiryDataMap_->getString("ulid"));
	auto expiryDate = longToDate(expiryDataMap_->getLong("expd"));
	QString expiryKey = ExchangeIdText[exchangeId] + "-" + underlyingId + "-" + expiryDate.toString("yyyyMMdd");
	auto it = _expiryDataMap.find(expiryKey);
	if (it != _expiryDataMap.end())
	{
		auto& expiryData = *it;
		for (auto const& key : expiryDataMap_->getMapNames())
		{
			if (key == "bost")
			{
				expiryData->baseOffset = expiryDataMap_->getInt(key);
				auto column = static_cast<int>(InstrumentColumnHeader::BASE_OFFSET);
				emit dataChanged(index(0, column), index(rowCount() - 1, column), { Qt::DisplayRole });
				emit expiryDataUpdated(exchangeId, underlyingId, expiryDate, ExpiryDataFields::BASEOFFSET);
			}
			if (key == "vost")
			{
				expiryData->volOffset = expiryDataMap_->getInt(key);
				auto column = static_cast<int>(InstrumentColumnHeader::VOL_OFFSET);
				emit dataChanged(index(0, column), index(rowCount() - 1, column), { Qt::DisplayRole });
				emit expiryDataUpdated(exchangeId, underlyingId, expiryDate, ExpiryDataFields::VOLOFFSET);
			}
			if (key == "pmdm")
			{
				expiryData->panicModeMultiplier = expiryDataMap_->getInt(key);
				auto column = static_cast<int>(InstrumentColumnHeader::PANIC_MODE_MULTIPLIER);
				emit dataChanged(index(0, column), index(rowCount() - 1, column), { Qt::DisplayRole });
				emit expiryDataUpdated(exchangeId, underlyingId, expiryDate, ExpiryDataFields::PANIC_MODE_MULTIPLIER);
				AbnormalNoticeDataModel::getInstance().setPanicModeMultiplier(exchangeId, underlyingId, expiryDate, expiryData->panicModeMultiplier);
			}
			if (key == "smmt")
			{
				expiryData->spreadManualMultiplier = expiryDataMap_->getInt(key);
				auto column = static_cast<int>(InstrumentColumnHeader::SPREAD_MANUAL_MULTIPLIER);
				emit dataChanged(index(0, column), index(rowCount() - 1, column), { Qt::DisplayRole });
				emit expiryDataUpdated(exchangeId, underlyingId, expiryDate, ExpiryDataFields::SPREAD_MANUAL_MULTIPLIER);
			}
			if (key == "idlt")
			{
				expiryData->isDeleted = expiryDataMap_->getBoolean(key);
				emit expiryDataUpdated(exchangeId, underlyingId, expiryDate, ExpiryDataFields::ISDELETED);
			}
			if (key == "ibos")
			{
				expiryData->impliedBaseOffset = expiryDataMap_->getInt(key);
				emit expiryDataUpdated(exchangeId, underlyingId, expiryDate, ExpiryDataFields::IMPLIED_BASEOFFSET);
				emit expiryImpliedBaseOffsetChanged(exchangeId, underlyingId, expiryDate);
			}
		}
	}
}

void InstrumentDataModel::onDataUpdate(shared_ptr<MapMessage> instrumentDataMap_)
{
	if (!_isDataInitialized)
		return;
	auto instrumentId = QString::fromStdString(instrumentDataMap_->getString("inid"));
	if (!_dataMap.contains(instrumentId)) return;
	auto rowData = _dataMap[instrumentId];

	auto& abnormalNotice = AbnormalNoticeDataModel::getInstance();

	for (auto const& key : instrumentDataMap_->getMapNames())
	{
		if (key == "b1p")
		{
			auto newPrice = instrumentDataMap_->getInt(key);
			auto column = static_cast<int>(InstrumentColumnHeader::MARKET_BID_PRICE);
			auto curIndex = index(rowData->instrumentIndex, column);
			if (rowData->marketBidPrice < newPrice)
			{
				auto &colorHandler = rowData->pMarketDataColorHandler;
				colorHandler->bidPriceColor = QColor(Qt::red);
				colorHandler->bidPriceTimer->start();
			}
			else if (rowData->marketBidPrice > newPrice)
			{
				auto &colorHandler = rowData->pMarketDataColorHandler;
				colorHandler->bidPriceColor = QColor(Qt::yellow);
				colorHandler->bidPriceTimer->start();
			}
			else
			{
				continue;
			}
			rowData->marketBidPrice = newPrice;
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole, Qt::BackgroundColorRole, Qt::TextColorRole });
		}
		else if (key == "a1p")
		{
			auto newPrice = instrumentDataMap_->getInt(key);
			auto column = static_cast<int>(InstrumentColumnHeader::MARKET_ASK_PRICE);
			auto curIndex = index(rowData->instrumentIndex, column);
			if (rowData->marketAskPrice < newPrice)
			{
				auto &colorHandler = rowData->pMarketDataColorHandler;
				colorHandler->askPriceColor = QColor(Qt::red);
				colorHandler->askPriceTimer->start();
			}
			else if (rowData->marketAskPrice > newPrice)
			{
				auto &colorHandler = rowData->pMarketDataColorHandler;
				colorHandler->askPriceColor = QColor(Qt::yellow);
				colorHandler->askPriceTimer->start();
			}
			else
			{
				continue;
			}
			rowData->marketAskPrice = newPrice;
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole, Qt::BackgroundColorRole, Qt::TextColorRole });
		}
		else if (key == "b1v")
		{
			auto newVolume = instrumentDataMap_->getInt(key);
			auto column = static_cast<int>(InstrumentColumnHeader::MARKET_BID_VOLUME);
			auto curIndex = index(rowData->instrumentIndex, column);
			if (rowData->marketBidVolume < newVolume)
			{
				auto &colorHandler = rowData->pMarketDataColorHandler;
				colorHandler->bidVolumeColor = QColor(Qt::red);
				colorHandler->bidVolumeTimer->start();
			}
			else if (rowData->marketBidVolume > newVolume)
			{
				auto &colorHandler = rowData->pMarketDataColorHandler;
				colorHandler->bidVolumeColor = QColor(Qt::yellow);
				colorHandler->bidVolumeTimer->start();
			}
			else
			{
				continue;
			}
			rowData->marketBidVolume = newVolume;
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole, Qt::BackgroundColorRole, Qt::TextColorRole });
		}
		else if (key == "a1v")
		{
			auto newVolume = instrumentDataMap_->getInt(key);
			auto column = static_cast<int>(InstrumentColumnHeader::MARKET_ASK_VOLUME);
			auto curIndex = index(rowData->instrumentIndex, column);
			if (rowData->marketAskVolume < newVolume)
			{
				auto &colorHandler = rowData->pMarketDataColorHandler;
				colorHandler->askVolumeColor = QColor(Qt::red);
				colorHandler->askVolumeTimer->start();
			}
			else if (rowData->marketAskVolume > newVolume)
			{
				auto &colorHandler = rowData->pMarketDataColorHandler;
				colorHandler->askVolumeColor = QColor(Qt::yellow);
				colorHandler->askVolumeTimer->start();
			}
			else
			{
				continue;
			}
			rowData->marketAskVolume = newVolume;
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole, Qt::BackgroundColorRole, Qt::TextColorRole });
		}
		else if (key == "b2p")
		{
			auto newPrice = instrumentDataMap_->getInt(key);
			auto column = static_cast<int>(InstrumentColumnHeader::MARKET_BID_PRICE2);
			auto curIndex = index(rowData->instrumentIndex, column);
			if (rowData->marketBidPrice2 < newPrice)
			{
				auto &colorHandler = rowData->pMarketDataColorHandler;
				colorHandler->bidPrice2Color = QColor(Qt::red);
				colorHandler->bidPrice2Timer->start();
			}
			else if (rowData->marketBidPrice2 > newPrice)
			{
				auto &colorHandler = rowData->pMarketDataColorHandler;
				colorHandler->bidPrice2Color = QColor(Qt::yellow);
				colorHandler->bidPrice2Timer->start();
			}
			else
			{
				continue;
			}
			rowData->marketBidPrice2 = newPrice;
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole, Qt::BackgroundColorRole, Qt::TextColorRole });
		}
		else if (key == "a2p")
		{
			auto newPrice = instrumentDataMap_->getInt(key);
			auto column = static_cast<int>(InstrumentColumnHeader::MARKET_ASK_PRICE2);
			auto curIndex = index(rowData->instrumentIndex, column);
			if (rowData->marketAskPrice2 < newPrice)
			{
				auto &colorHandler = rowData->pMarketDataColorHandler;
				colorHandler->askPrice2Color = QColor(Qt::red);
				colorHandler->askPrice2Timer->start();
			}
			else if (rowData->marketAskPrice2 > newPrice)
			{
				auto &colorHandler = rowData->pMarketDataColorHandler;
				colorHandler->askPrice2Color = QColor(Qt::yellow);
				colorHandler->askPrice2Timer->start();
			}
			else
			{
				continue;
			}
			rowData->marketAskPrice2 = newPrice;
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole, Qt::BackgroundColorRole, Qt::TextColorRole });
		}
		else if (key == "b2v")
		{
			auto newVolume = instrumentDataMap_->getInt(key);
			auto column = static_cast<int>(InstrumentColumnHeader::MARKET_BID_VOLUME2);
			auto curIndex = index(rowData->instrumentIndex, column);
			if (rowData->marketBidVolume2 < newVolume)
			{
				auto &colorHandler = rowData->pMarketDataColorHandler;
				colorHandler->bidVolume2Color = QColor(Qt::red);
				colorHandler->bidVolume2Timer->start();
			}
			else if (rowData->marketBidVolume2 > newVolume)
			{
				auto &colorHandler = rowData->pMarketDataColorHandler;
				colorHandler->bidVolume2Color = QColor(Qt::yellow);
				colorHandler->bidVolume2Timer->start();
			}
			else
			{
				continue;
			}
			rowData->marketBidVolume2 = newVolume;
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole, Qt::BackgroundColorRole, Qt::TextColorRole });
		}
		else if (key == "a2v")
		{
			auto newVolume = instrumentDataMap_->getInt(key);
			auto column = static_cast<int>(InstrumentColumnHeader::MARKET_ASK_VOLUME2);
			auto curIndex = index(rowData->instrumentIndex, column);
			if (rowData->marketAskVolume2 < newVolume)
			{
				auto &colorHandler = rowData->pMarketDataColorHandler;
				colorHandler->askVolume2Color = QColor(Qt::red);
				colorHandler->askVolume2Timer->start();
			}
			else if (rowData->marketAskVolume2 > newVolume)
			{
				auto &colorHandler = rowData->pMarketDataColorHandler;
				colorHandler->askVolume2Color = QColor(Qt::yellow);
				colorHandler->askVolume2Timer->start();
			}
			else
			{
				continue;
			}
			rowData->marketAskVolume2 = newVolume;
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole, Qt::BackgroundColorRole, Qt::TextColorRole });
		}
		else if (key == "b3p")
		{
			auto newPrice = instrumentDataMap_->getInt(key);
			auto column = static_cast<int>(InstrumentColumnHeader::MARKET_BID_PRICE3);
			auto curIndex = index(rowData->instrumentIndex, column);
			if (rowData->marketBidPrice3 < newPrice)
			{
				auto &colorHandler = rowData->pMarketDataColorHandler;
				colorHandler->bidPrice3Color = QColor(Qt::red);
				colorHandler->bidPrice3Timer->start();
			}
			else if (rowData->marketBidPrice3 > newPrice)
			{
				auto &colorHandler = rowData->pMarketDataColorHandler;
				colorHandler->bidPrice3Color = QColor(Qt::yellow);
				colorHandler->bidPrice3Timer->start();
			}
			else
			{
				continue;
			}
			rowData->marketBidPrice3 = newPrice;
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole, Qt::BackgroundColorRole, Qt::TextColorRole });
		}
		else if (key == "a3p")
		{
			auto newPrice = instrumentDataMap_->getInt(key);
			auto column = static_cast<int>(InstrumentColumnHeader::MARKET_ASK_PRICE3);
			auto curIndex = index(rowData->instrumentIndex, column);
			if (rowData->marketAskPrice3 < newPrice)
			{
				auto &colorHandler = rowData->pMarketDataColorHandler;
				colorHandler->askPrice3Color = QColor(Qt::red);
				colorHandler->askPrice3Timer->start();
			}
			else if (rowData->marketAskPrice3 > newPrice)
			{
				auto &colorHandler = rowData->pMarketDataColorHandler;
				colorHandler->askPrice3Color = QColor(Qt::yellow);
				colorHandler->askPrice3Timer->start();
			}
			else
			{
				continue;
			}
			rowData->marketAskPrice3 = newPrice;
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole, Qt::BackgroundColorRole, Qt::TextColorRole });
		}
		else if (key == "b3v")
		{
			auto newVolume = instrumentDataMap_->getInt(key);
			auto column = static_cast<int>(InstrumentColumnHeader::MARKET_BID_VOLUME3);
			auto curIndex = index(rowData->instrumentIndex, column);
			if (rowData->marketBidVolume3 < newVolume)
			{
				auto &colorHandler = rowData->pMarketDataColorHandler;
				colorHandler->bidVolume3Color = QColor(Qt::red);
				colorHandler->bidVolume3Timer->start();
			}
			else if (rowData->marketBidVolume3 > newVolume)
			{
				auto &colorHandler = rowData->pMarketDataColorHandler;
				colorHandler->bidVolume3Color = QColor(Qt::yellow);
				colorHandler->bidVolume3Timer->start();
			}
			else
			{
				continue;
			}
			rowData->marketBidVolume3 = newVolume;
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole, Qt::BackgroundColorRole, Qt::TextColorRole });
		}
		else if (key == "a3v")
		{
			auto newVolume = instrumentDataMap_->getInt(key);
			auto column = static_cast<int>(InstrumentColumnHeader::MARKET_ASK_VOLUME3);
			auto curIndex = index(rowData->instrumentIndex, column);
			if (rowData->marketAskVolume3 < newVolume)
			{
				auto &colorHandler = rowData->pMarketDataColorHandler;
				colorHandler->askVolume3Color = QColor(Qt::red);
				colorHandler->askVolume3Timer->start();
			}
			else if (rowData->marketAskVolume3 > newVolume)
			{
				auto &colorHandler = rowData->pMarketDataColorHandler;
				colorHandler->askVolume3Color = QColor(Qt::yellow);
				colorHandler->askVolume3Timer->start();
			}
			else
			{
				continue;
			}
			rowData->marketAskVolume3 = newVolume;
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole, Qt::BackgroundColorRole, Qt::TextColorRole });
		}
		else if (key == "b4p")
		{
			auto newPrice = instrumentDataMap_->getInt(key);
			auto column = static_cast<int>(InstrumentColumnHeader::MARKET_BID_PRICE4);
			auto curIndex = index(rowData->instrumentIndex, column);
			if (rowData->marketBidPrice4 < newPrice)
			{
				auto &colorHandler = rowData->pMarketDataColorHandler;
				colorHandler->bidPrice4Color = QColor(Qt::red);
				colorHandler->bidPrice4Timer->start();
			}
			else if (rowData->marketBidPrice4 > newPrice)
			{
				auto &colorHandler = rowData->pMarketDataColorHandler;
				colorHandler->bidPrice4Color = QColor(Qt::yellow);
				colorHandler->bidPrice4Timer->start();
			}
			else
			{
				continue;
			}
			rowData->marketBidPrice4 = newPrice;
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole, Qt::BackgroundColorRole, Qt::TextColorRole });
		}
		else if (key == "a4p")
		{
			auto newPrice = instrumentDataMap_->getInt(key);
			auto column = static_cast<int>(InstrumentColumnHeader::MARKET_ASK_PRICE4);
			auto curIndex = index(rowData->instrumentIndex, column);
			if (rowData->marketAskPrice4 < newPrice)
			{
				auto &colorHandler = rowData->pMarketDataColorHandler;
				colorHandler->askPrice4Color = QColor(Qt::red);
				colorHandler->askPrice4Timer->start();
			}
			else if (rowData->marketAskPrice4 > newPrice)
			{
				auto &colorHandler = rowData->pMarketDataColorHandler;
				colorHandler->askPrice4Color = QColor(Qt::yellow);
				colorHandler->askPrice4Timer->start();
			}
			else
			{
				continue;
			}
			rowData->marketAskPrice4 = newPrice;
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole, Qt::BackgroundColorRole, Qt::TextColorRole });
		}
		else if (key == "b4v")
		{
			auto newVolume = instrumentDataMap_->getInt(key);
			auto column = static_cast<int>(InstrumentColumnHeader::MARKET_BID_VOLUME4);
			auto curIndex = index(rowData->instrumentIndex, column);
			if (rowData->marketBidVolume4 < newVolume)
			{
				auto &colorHandler = rowData->pMarketDataColorHandler;
				colorHandler->bidVolume4Color = QColor(Qt::red);
				colorHandler->bidVolume4Timer->start();
			}
			else if (rowData->marketBidVolume4 > newVolume)
			{
				auto &colorHandler = rowData->pMarketDataColorHandler;
				colorHandler->bidVolume4Color = QColor(Qt::yellow);
				colorHandler->bidVolume4Timer->start();
			}
			else
			{
				continue;
			}
			rowData->marketBidVolume4 = newVolume;
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole, Qt::BackgroundColorRole, Qt::TextColorRole });
		}
		else if (key == "a4v")
		{
			auto newVolume = instrumentDataMap_->getInt(key);
			auto column = static_cast<int>(InstrumentColumnHeader::MARKET_ASK_VOLUME4);
			auto curIndex = index(rowData->instrumentIndex, column);
			if (rowData->marketAskVolume4 < newVolume)
			{
				auto &colorHandler = rowData->pMarketDataColorHandler;
				colorHandler->askVolume4Color = QColor(Qt::red);
				colorHandler->askVolume4Timer->start();
			}
			else if (rowData->marketAskVolume4 > newVolume)
			{
				auto &colorHandler = rowData->pMarketDataColorHandler;
				colorHandler->askVolume4Color = QColor(Qt::yellow);
				colorHandler->askVolume4Timer->start();
			}
			else
			{
				continue;
			}
			rowData->marketAskVolume4 = newVolume;
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole, Qt::BackgroundColorRole, Qt::TextColorRole });
		}
		else if (key == "b5p")
		{
			auto newPrice = instrumentDataMap_->getInt(key);
			auto column = static_cast<int>(InstrumentColumnHeader::MARKET_BID_PRICE5);
			auto curIndex = index(rowData->instrumentIndex, column);
			if (rowData->marketBidPrice5 < newPrice)
			{
				auto &colorHandler = rowData->pMarketDataColorHandler;
				colorHandler->bidPrice5Color = QColor(Qt::red);
				colorHandler->bidPrice5Timer->start();
			}
			else if (rowData->marketBidPrice5 > newPrice)
			{
				auto &colorHandler = rowData->pMarketDataColorHandler;
				colorHandler->bidPrice5Color = QColor(Qt::yellow);
				colorHandler->bidPrice5Timer->start();
			}
			else
			{
				continue;
			}
			rowData->marketBidPrice5 = newPrice;
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole, Qt::BackgroundColorRole, Qt::TextColorRole });
		}
		else if (key == "a5p")
		{
			auto newPrice = instrumentDataMap_->getInt(key);
			auto column = static_cast<int>(InstrumentColumnHeader::MARKET_ASK_PRICE5);
			auto curIndex = index(rowData->instrumentIndex, column);
			if (rowData->marketAskPrice5 < newPrice)
			{
				auto &colorHandler = rowData->pMarketDataColorHandler;
				colorHandler->askPrice5Color = QColor(Qt::red);
				colorHandler->askPrice5Timer->start();
			}
			else if (rowData->marketAskPrice5 > newPrice)
			{
				auto &colorHandler = rowData->pMarketDataColorHandler;
				colorHandler->askPrice5Color = QColor(Qt::yellow);
				colorHandler->askPrice5Timer->start();
			}
			else
			{
				continue;
			}
			rowData->marketAskPrice5 = newPrice;
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole, Qt::BackgroundColorRole, Qt::TextColorRole });
		}
		else if (key == "b5v")
		{
			auto newVolume = instrumentDataMap_->getInt(key);
			auto column = static_cast<int>(InstrumentColumnHeader::MARKET_BID_VOLUME5);
			auto curIndex = index(rowData->instrumentIndex, column);
			if (rowData->marketBidVolume5 < newVolume)
			{
				auto &colorHandler = rowData->pMarketDataColorHandler;
				colorHandler->bidVolume5Color = QColor(Qt::red);
				colorHandler->bidVolume5Timer->start();
			}
			else if (rowData->marketBidVolume5 > newVolume)
			{
				auto &colorHandler = rowData->pMarketDataColorHandler;
				colorHandler->bidVolume5Color = QColor(Qt::yellow);
				colorHandler->bidVolume5Timer->start();
			}
			else
			{
				continue;
			}
			rowData->marketBidVolume5 = newVolume;
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole, Qt::BackgroundColorRole, Qt::TextColorRole });
		}
		else if (key == "a5v")
		{
			auto newVolume = instrumentDataMap_->getInt(key);
			auto column = static_cast<int>(InstrumentColumnHeader::MARKET_ASK_VOLUME5);
			auto curIndex = index(rowData->instrumentIndex, column);
			if (rowData->marketAskVolume5 < newVolume)
			{
				auto &colorHandler = rowData->pMarketDataColorHandler;
				colorHandler->askVolume5Color = QColor(Qt::red);
				colorHandler->askVolume5Timer->start();
			}
			else if (rowData->marketAskVolume5 > newVolume)
			{
				auto &colorHandler = rowData->pMarketDataColorHandler;
				colorHandler->askVolume5Color = QColor(Qt::yellow);
				colorHandler->askVolume5Timer->start();
			}
			else
			{
				continue;
			}
			rowData->marketAskVolume5 = newVolume;
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole, Qt::BackgroundColorRole, Qt::TextColorRole });
		}
		/*else if (key == "thpr")
		{
			rowData->theoreticalPrice = instrumentDataMap_->getInt(key) / (double)rowData->minTickMultiplier;
			auto column = static_cast<int>(InstrumentColumnHeader::THEORETICAL_PRICE);
			auto curIndex = index(rowData->instrumentIndex, column);
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole });
			emit dataChanged(index(rowData->instrumentIndex, static_cast<int>(InstrumentColumnHeader::MARKET_BID_PRICE)),
				index(rowData->instrumentIndex, static_cast<int>(InstrumentColumnHeader::MARKET_BID_PRICE)), { TextColorRole });
			emit dataChanged(index(rowData->instrumentIndex, static_cast<int>(InstrumentColumnHeader::MARKET_ASK_PRICE)),
				index(rowData->instrumentIndex, static_cast<int>(InstrumentColumnHeader::MARKET_ASK_PRICE)), { TextColorRole });
		}*/
		/*else if (key == "thvl")
		{
			rowData->theoreticalVolatility = instrumentDataMap_->getInt(key) / (double)DOUBLE_MULTIPLIER;
			auto column = static_cast<int>(InstrumentColumnHeader::THEORETICAL_VOLATILITY);
			auto curIndex = index(rowData->instrumentIndex, column);
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole });
		}*/
		else if (key == "lpom")
		{
			rowData->lastPriceOnMarket = instrumentDataMap_->getInt(key);
			auto column = static_cast<int>(InstrumentColumnHeader::LAST_PRICE_ON_MARKET);
			auto curIndex = index(rowData->instrumentIndex, column);
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole, Qt::BackgroundColorRole });
		}
		else if (key == "ulim")
		{
			rowData->upperLimit = instrumentDataMap_->getInt(key);
			auto column = static_cast<int>(InstrumentColumnHeader::UPPER_LIMIT);
			auto curIndex = index(rowData->instrumentIndex, column);
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole, Qt::BackgroundColorRole });
		}
		else if (key == "llim")
		{
			rowData->lowerLimit = instrumentDataMap_->getInt(key);
			auto column = static_cast<int>(InstrumentColumnHeader::LOWER_LIMIT);
			auto curIndex = index(rowData->instrumentIndex, column);
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole, Qt::BackgroundColorRole });
		}
		else if (key == "pstp")
		{
			rowData->preSettlePrice = instrumentDataMap_->getInt(key);
			auto column = static_cast<int>(InstrumentColumnHeader::PRE_SETTLE_PRICE);
			auto curIndex = index(rowData->instrumentIndex, column);
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole, Qt::BackgroundColorRole });
		}
		else if (key == "mktv")
		{
			auto newVolume = instrumentDataMap_->getLong(key);
			auto column = static_cast<int>(InstrumentColumnHeader::MARKET_VOLUME);
			auto curIndex = index(rowData->instrumentIndex, column);
			if (rowData->marketVolume < newVolume)
			{
				auto &colorHandler = rowData->pMarketDataColorHandler;
				colorHandler->marketVolumeColor = QColor(Qt::red);
				colorHandler->marketVolumeTimer->start();
			}
			else
			{
				continue;
			}
			rowData->marketVolume = newVolume;
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole, Qt::BackgroundColorRole, Qt::TextColorRole });
		}
		else if (key == "mktt")
		{
			rowData->marketTurnover = instrumentDataMap_->getLong(key);
			auto column = static_cast<int>(InstrumentColumnHeader::MARKET_TURNOVER);
			auto curIndex = index(rowData->instrumentIndex, column);
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole, Qt::BackgroundColorRole });
		}
		else if (key == "lPos")
		{
			rowData->longPosition = instrumentDataMap_->getInt(key);
			auto column = static_cast<int>(InstrumentColumnHeader::LONG_POSITION);
			auto curIndex = index(rowData->instrumentIndex, column);
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole, Qt::BackgroundColorRole });
		}
		else if (key == "sPos")
		{
			rowData->shortPosition = instrumentDataMap_->getInt(key);
			auto column = static_cast<int>(InstrumentColumnHeader::SHORT_POSITION);
			auto curIndex = index(rowData->instrumentIndex, column);
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole, Qt::BackgroundColorRole });
		}
		else if (key == "osad")
		{
			rowData->offsetAdjustment = instrumentDataMap_->getInt(key);
			auto column = static_cast<int>(InstrumentColumnHeader::OFFSET_ADJUSTMENT);
			auto curIndex = index(rowData->instrumentIndex, column);
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole, Qt::BackgroundColorRole });
		}
		else if (key == "voad")
		{
			rowData->volatilityAdjustment = instrumentDataMap_->getInt(key);
			auto column = static_cast<int>(InstrumentColumnHeader::VOLATILITY_ADJUSTMENT);
			auto curIndex = index(rowData->instrumentIndex, column);
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole, Qt::BackgroundColorRole });
		}
		else if (key == "crve")
		{
			rowData->curveName = QString::fromStdString(instrumentDataMap_->getString(key));
			auto column = static_cast<int>(InstrumentColumnHeader::CURVE_ID);
			auto curIndex = index(rowData->instrumentIndex, column);
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole });
		}
		else if (key == "oBid")
		{
			rowData->bidOffset = instrumentDataMap_->getInt(key);
			auto column = static_cast<int>(InstrumentColumnHeader::BIDOFFSET);
			auto curIndex = index(rowData->instrumentIndex, column);
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole, Qt::BackgroundColorRole });
		}
		else if (key == "oAsk")
		{
			rowData->askOffset = instrumentDataMap_->getInt(key);
			auto column = static_cast<int>(InstrumentColumnHeader::ASKOFFSET);
			auto curIndex = index(rowData->instrumentIndex, column);
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole, Qt::BackgroundColorRole });
		}
		else if (key == "biid")
		{
			rowData->baseInstrumentId = QString::fromStdString(instrumentDataMap_->getString(key));
			rowData->pBaseInstrument = _dataMap.value(rowData->baseInstrumentId, std::shared_ptr<InstrumentData>{});
			auto column = static_cast<int>(InstrumentColumnHeader::BASE_INSTRUMENT_ID);
			auto curIndex = index(rowData->instrumentIndex, column);
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole, Qt::BackgroundColorRole });

			// 解决一改一片基础合约，频繁rebuildRiskTree [7/1/2020 liujl5] 
			baseInstrumentChangedList << rowData->instrumentId;
			QTimer::singleShot(500, this, SLOT(onBaseInstrumentChanged()));
		}
		else if (key == "opmd")
		{
			rowData->optionPricingModel = static_cast<OptionPricingModel>(instrumentDataMap_->getByte(key));
			auto column = static_cast<int>(InstrumentColumnHeader::OPTION_PRICING_MODEL);
			auto curIndex = index(rowData->instrumentIndex, column);
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole, Qt::BackgroundColorRole });
		}
		else if (key == "exft")
		{
			rowData->isExcludeFromCurveFitting = instrumentDataMap_->getBoolean(key);
		}
		else if (key == "ycid")
		{
			rowData->yieldcurveId = instrumentDataMap_->getInt(key);
			auto column = static_cast<int>(InstrumentColumnHeader::YIELDCURVE_ID);
			auto curIndex = index(rowData->instrumentIndex, column);
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole, Qt::BackgroundColorRole });
		}
		else if (key == "binm")
		{
			rowData->baseInstrumentMultiplier = instrumentDataMap_->getInt(key);
			auto column = static_cast<int>(InstrumentColumnHeader::BASE_INSTRUMENT_MULTIPLIER);
			auto curIndex = index(rowData->instrumentIndex, column);
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole, Qt::BackgroundColorRole });
		}
		else if (key == "tdst")
		{
			rowData->tradingStatus = static_cast<InstrumentTradingStatus>(instrumentDataMap_->getByte(key));
			auto column = static_cast<int>(InstrumentColumnHeader::TRADING_STATUS);
			auto curIndex = index(rowData->instrumentIndex, column);
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole, Qt::BackgroundColorRole });
		}
		else if (key == "ciid")
		{
			rowData->childInstrumentIds = QString::fromStdString(instrumentDataMap_->getString(key)).split(INNER_LEVEL_1_DELIMINATOR);
		}
		else if (key == "mivo")
		{
			rowData->minVolume = instrumentDataMap_->getInt(key);
			auto column = static_cast<int>(InstrumentColumnHeader::MIN_VOLUME);
			auto curIndex = index(rowData->instrumentIndex, column);
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole, Qt::BackgroundColorRole });
		}
		else if (key == "ires")
		{
			rowData->isResponding = instrumentDataMap_->getBoolean(key);
			auto column = static_cast<int>(InstrumentColumnHeader::IS_RESPONDING);
			auto curIndex = index(rowData->instrumentIndex, column);
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole, Qt::BackgroundColorRole });


			// 解决一改一片isResponding，频繁rebuildRiskTree [7/1/2020 liujl5] 
			respondingChangedList << rowData->instrumentId;
			QTimer::singleShot(500, this, SLOT(onRespondingChanged()));
		}
		else if (key == "obrs")
		{
			rowData->obligatedResponseSec = instrumentDataMap_->getLong(key);
			auto column = static_cast<int>(InstrumentColumnHeader::OBLIGATED_RESPONSE_SEC);
			auto curIndex = index(rowData->instrumentIndex, column);
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole, Qt::BackgroundColorRole });
		}
		else if (key == "mrds")
		{
			rowData->maxResponseDelaySec = instrumentDataMap_->getLong(key);
			auto column = static_cast<int>(InstrumentColumnHeader::MAX_RESPONSE_DELAY_SEC);
			auto curIndex = index(rowData->instrumentIndex, column);
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole, Qt::BackgroundColorRole });
		}
		else if (key == "mtqc")
		{
			rowData->maxTotalCancelCount = instrumentDataMap_->getInt(key);
			auto column = static_cast<int>(InstrumentColumnHeader::MAX_TOTAL_CANCEL_COUNT);
			auto curIndex = index(rowData->instrumentIndex, column);
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole, Qt::BackgroundColorRole });
		}
		else if (key == "ulid")
		{
			rowData->underlyingId = QString::fromStdString(instrumentDataMap_->getString(key));
			auto column = static_cast<int>(InstrumentColumnHeader::UNDERLYING_ID);
			auto curIndex = index(rowData->instrumentIndex, column);
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole, Qt::BackgroundColorRole });
		}
		else if (key == "mitk")
		{
			rowData->mintick = instrumentDataMap_->getDouble(key);
			rowData->minTickMultiplier = rowData->mintick >= 1 ? 1 : static_cast<int>(1 / rowData->mintick + 0.5);
			rowData->numOfDigits = max<int>(0, ceil(-log10(rowData->mintick)));
			auto marketBidPriceColumn = static_cast<int>(InstrumentColumnHeader::MARKET_BID_PRICE);
			auto marketBidPriceIndex = index(rowData->instrumentIndex, marketBidPriceColumn);
			emit dataChanged(marketBidPriceIndex, marketBidPriceIndex, { Qt::DisplayRole });
			auto marketAskPriceColumn = static_cast<int>(InstrumentColumnHeader::MARKET_ASK_PRICE);
			auto marketAskPriceIndex = index(rowData->instrumentIndex, marketAskPriceColumn);
			emit dataChanged(marketAskPriceIndex, marketAskPriceIndex, { Qt::DisplayRole });
			auto baseOffsetColumn = static_cast<int>(InstrumentColumnHeader::BASE_OFFSET);
			auto baseOffsetIndex = index(rowData->instrumentIndex, baseOffsetColumn);
			emit dataChanged(baseOffsetIndex, baseOffsetIndex, { Qt::DisplayRole });
			emit dataChanged(index(rowData->instrumentIndex, 0), index(rowData->instrumentIndex, static_cast<int>(InstrumentColumnHeader::Count)), { Qt::DisplayRole });
		}
		else if (key == "offc")
		{
			rowData->obligationFullfilCount = instrumentDataMap_->getInt(key);
		}
		else if (key == "ockc")
		{
			rowData->obligationCheckCount = instrumentDataMap_->getInt(key);
		}
		else if (key == "tscc")
		{
			rowData->totalSendCount = instrumentDataMap_->getInt(key);
		}
		else if (key == "tqct")
		{
			rowData->totalCancelCount = instrumentDataMap_->getInt(key);
			auto column = static_cast<int>(InstrumentColumnHeader::TOTAL_CANCEL_COUNT);
			auto curIndex = index(rowData->instrumentIndex, column);
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole, Qt::BackgroundColorRole });
		}
		else if (key == "sosv")
		{
			rowData->selfOrderSentVolume = instrumentDataMap_->getInt(key);
		}
		else if (key == "tpos")
		{
			//  [6/29/2020 liujl5]
			int targetPosition = instrumentDataMap_->getInt(key);
			if (targetPosition != rowData->targetPosition)
			{
				rowData->targetPosition = targetPosition;
				auto column = static_cast<int>(InstrumentColumnHeader::TARGET_POSITION);
				auto curIndex = index(rowData->instrumentIndex, column);
				emit dataChanged(curIndex, curIndex, { Qt::DisplayRole, Qt::BackgroundColorRole });
			} 
		}else if (key == "bfdr") 
		{ 
			rowData->bidFader = instrumentDataMap_->getInt/*getDouble*/(key);
			auto column = static_cast<int>(InstrumentColumnHeader::BID_FADER); 
			auto curIndex = index(rowData->instrumentIndex, column); 
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole, Qt::BackgroundColorRole });
		}
		else if (key == "afdr")  
		{ 
			rowData->askFader = instrumentDataMap_->getInt/*getDouble*/(key);
			auto column = static_cast<int>(InstrumentColumnHeader::ASK_FADER); 
			auto curIndex = index(rowData->instrumentIndex, column); 
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole, Qt::BackgroundColorRole });
 		} 
		else if (key == "nvtd") 
		{ 
			rowData->netVolumeTraded = instrumentDataMap_->getInt(key);
			auto column = static_cast<int>(InstrumentColumnHeader::NET_VOLUME_TRADED);			 
			auto curIndex = index(rowData->instrumentIndex, column);
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole, Qt::BackgroundColorRole }); 
		}
		else if (key.substr(0, 4) == "bidP")
		{
			int level = stoi(key.substr(4));
			rowData->ownBidPrice[level] = instrumentDataMap_->getInt(key);
			auto column = static_cast<int>(InstrumentColumnHeader::OWN_BID_PRICE1);
			auto curIndex = index(rowData->instrumentIndex, column);
			auto marketBidPriceIndex = index(rowData->instrumentIndex, static_cast<int>(InstrumentColumnHeader::MARKET_BID_PRICE));
			auto ownAskPriceIndex = index(rowData->instrumentIndex, static_cast<int>(InstrumentColumnHeader::OWN_ASK_PRICE1));
			emit dataChanged(marketBidPriceIndex, marketBidPriceIndex, { Qt::TextColorRole });
			emit dataChanged(ownAskPriceIndex, ownAskPriceIndex, { Qt::BackgroundColorRole });
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole, Qt::BackgroundColorRole });
		}
		else if (key.substr(0, 4) == "askP")
		{
			int level = stoi(key.substr(4));
			rowData->ownAskPrice[level] = instrumentDataMap_->getInt(key);
			auto column = static_cast<int>(InstrumentColumnHeader::OWN_ASK_PRICE1);
			auto curIndex = index(rowData->instrumentIndex, column);
			auto marketAskPriceIndex = index(rowData->instrumentIndex, static_cast<int>(InstrumentColumnHeader::MARKET_ASK_PRICE));
			auto ownBidPriceIndex = index(rowData->instrumentIndex, static_cast<int>(InstrumentColumnHeader::OWN_BID_PRICE1));
			emit dataChanged(marketAskPriceIndex, marketAskPriceIndex, { Qt::TextColorRole });
			emit dataChanged(ownBidPriceIndex, ownBidPriceIndex, { Qt::BackgroundColorRole });
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole, Qt::BackgroundColorRole });
		}
		else if (key.substr(0, 4) == "bidV")
		{
			int level = stoi(key.substr(4));
			rowData->ownBidVolume[level] = instrumentDataMap_->getInt(key);
			auto column = static_cast<int>(InstrumentColumnHeader::OWN_BID_VOLUME1);
			auto curIndex = index(rowData->instrumentIndex, column);
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole, Qt::BackgroundColorRole });
		}
		else if (key.substr(0, 4) == "askV")
		{
			int level = stoi(key.substr(4));
			rowData->ownAskVolume[level] = instrumentDataMap_->getInt(key);
			auto column = static_cast<int>(InstrumentColumnHeader::OWN_ASK_VOLUME1);
			auto curIndex = index(rowData->instrumentIndex, column);
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole, Qt::BackgroundColorRole });
		}
		else if (key.substr(0, 4) == "bdal")
		{
			int level = stoi(key.substr(4));
			rowData->bidSideAllowed[level] = instrumentDataMap_->getInt(key);
			abnormalNotice.setBidSideAllowed(rowData->instrumentId, level, rowData->bidSideAllowed[level]);
			auto column = static_cast<int>(InstrumentColumnHeader::BID_SIDE_ALLOWED);
			auto curIndex = index(rowData->instrumentIndex, column);
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole, Qt::BackgroundColorRole });
		}

		else if (key.substr(0, 4) == "akal")
		{
			int level = stoi(key.substr(4));
			rowData->askSideAllowed[level] = instrumentDataMap_->getInt(key);
			abnormalNotice.setAskSideAllowed(rowData->instrumentId, level, rowData->askSideAllowed[level]);
			auto column = static_cast<int>(InstrumentColumnHeader::ASK_SIDE_ALLOWED);
			auto curIndex = index(rowData->instrumentIndex, column);
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole, Qt::BackgroundColorRole });
		}
		else if (key.substr(0, 4) == "aaca")
		{
			int level = stoi(key.substr(4));
			rowData->askSideTradesAutoClearAllowed[level] = instrumentDataMap_->getInt(key);
			auto column = static_cast<int>(InstrumentColumnHeader::ASK_SIDE_AUTO_CLEAR_ALLOWED);
			auto curIndex = index(rowData->instrumentIndex, column);
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole, Qt::BackgroundColorRole });
		}
		else if (key.substr(0, 4) == "baca")
		{
			int level = stoi(key.substr(4));
			rowData->bidSideTradesAutoClearAllowed[level] = instrumentDataMap_->getInt(key);
			auto column = static_cast<int>(InstrumentColumnHeader::BID_SIDE_AUTO_CLEAR_ALLOWED);
			auto curIndex = index(rowData->instrumentIndex, column);
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole, Qt::BackgroundColorRole });
		}
		else if (key.substr(0, 4) == "bdtd")
		{
			int level = stoi(key.substr(4));
			rowData->bidSideTraded[level] = instrumentDataMap_->getInt(key);
			abnormalNotice.setBidSideTraded(rowData->instrumentId, level, rowData->bidSideTraded[level]);
			auto column = static_cast<int>(InstrumentColumnHeader::BID_SIDE_TRADED);
			auto curIndex = index(rowData->instrumentIndex, column);
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole, Qt::BackgroundColorRole });
		}
		else if (key.substr(0, 4) == "aktd")
		{
			int level = stoi(key.substr(4));
			rowData->askSideTraded[level] = instrumentDataMap_->getInt(key);
			abnormalNotice.setAskSideTraded(rowData->instrumentId, level, rowData->askSideTraded[level]);
			auto column = static_cast<int>(InstrumentColumnHeader::ASK_SIDE_TRADED);
			auto curIndex = index(rowData->instrumentIndex, column);
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole, Qt::BackgroundColorRole });
		}
		else if (key.substr(0, 4) == "bstc")
		{
			int level = stoi(key.substr(4));
			rowData->bidSideTradedToClear[level] = instrumentDataMap_->getInt(key);
			//abnormalNotice.setBidSideTraded(rowData->instrumentId, level, rowData->bidSideTraded[level]);
			auto column = static_cast<int>(InstrumentColumnHeader::BID_SIDE_TRADED_TO_CLEAR);
			auto curIndex = index(rowData->instrumentIndex, column);
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole, Qt::BackgroundColorRole });
		}
		else if (key.substr(0, 4) == "astc")
		{
			int level = stoi(key.substr(4));
			rowData->askSideTradedToClear[level] = instrumentDataMap_->getInt(key);
			//abnormalNotice.setBidSideTraded(rowData->instrumentId, level, rowData->bidSideTraded[level]);
			auto column = static_cast<int>(InstrumentColumnHeader::ASK_SIDE_TRADED_TO_CLEAR);
			auto curIndex = index(rowData->instrumentIndex, column);
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole, Qt::BackgroundColorRole });
		}
		else if (key.substr(0, 4) == "bsst")
		{
			int level = stoi(key.substr(4));
			rowData->ownBidStatus[level] = static_cast<OrderStatus>(instrumentDataMap_->getByte(key));
			auto column = static_cast<int>(InstrumentColumnHeader::BID_STATUS);
			auto curIndex = index(rowData->instrumentIndex, column);
			auto ownBidPriceIndex = index(rowData->instrumentIndex, static_cast<int>(InstrumentColumnHeader::OWN_BID_PRICE1));
			auto ownBidVolumeIndex = index(rowData->instrumentIndex, static_cast<int>(InstrumentColumnHeader::OWN_BID_VOLUME1));
			auto bestBidIndex = index(rowData->instrumentIndex, static_cast<int>(InstrumentColumnHeader::BEST_BID));
			auto marketBidPriceIndex = index(rowData->instrumentIndex, static_cast<int>(InstrumentColumnHeader::MARKET_BID_PRICE));
			emit dataChanged(marketBidPriceIndex, marketBidPriceIndex, { Qt::TextColorRole });
			emit dataChanged(curIndex, curIndex, { DisplayRole, BackgroundColorRole });
			emit dataChanged(ownBidPriceIndex, ownBidPriceIndex);
			emit dataChanged(ownBidVolumeIndex, ownBidVolumeIndex);
		}
		else if (key.substr(0, 4) == "asst")
		{
			int level = stoi(key.substr(4));
			rowData->ownAskStatus[level] = static_cast<OrderStatus>(instrumentDataMap_->getByte(key));
			auto column = static_cast<int>(InstrumentColumnHeader::ASK_STATUS);
			auto curIndex = index(rowData->instrumentIndex, column);
			auto ownAskPriceIndex = index(rowData->instrumentIndex, static_cast<int>(InstrumentColumnHeader::OWN_ASK_PRICE1));
			auto ownAskVolumeIndex = index(rowData->instrumentIndex, static_cast<int>(InstrumentColumnHeader::OWN_ASK_VOLUME1));
			auto marketAskPriceIndex = index(rowData->instrumentIndex, static_cast<int>(InstrumentColumnHeader::MARKET_ASK_PRICE));
			emit dataChanged(marketAskPriceIndex, marketAskPriceIndex, { Qt::TextColorRole });
			emit dataChanged(curIndex, curIndex, { DisplayRole, BackgroundColorRole });
			emit dataChanged(ownAskPriceIndex, ownAskPriceIndex);
			emit dataChanged(ownAskVolumeIndex, ownAskVolumeIndex);
		}
		else if (key.substr(0, 4) == "lots")
		{
			int level = stoi(key.substr(4));
			rowData->lots[level] = instrumentDataMap_->getInt(key);
			auto column = static_cast<int>(InstrumentColumnHeader::LOTS);
			auto curIndex = index(rowData->instrumentIndex, column);
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole, Qt::BackgroundColorRole });
		}
		else if (key.substr(0, 4) == "rtrs")
		{
			int level = stoi(key.substr(4));
			rowData->retries[level] = instrumentDataMap_->getInt(key);
			abnormalNotice.setRetries(rowData->instrumentId, _level, rowData->retries[level]);
			auto column = static_cast<int>(InstrumentColumnHeader::RETIRES);
			auto curIndex = index(rowData->instrumentIndex, column);
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole, Qt::BackgroundColorRole });
		}
		else if (key.substr(0, 4) == "mart")
		{
			int level = stoi(key.substr(4));
			rowData->maxRetries[level] = instrumentDataMap_->getInt(key);
			abnormalNotice.setMaxRetries(rowData->instrumentId, level, rowData->maxRetries[level]);
			auto column = static_cast<int>(InstrumentColumnHeader::MAX_RETIRES);
			auto curIndex = index(rowData->instrumentIndex, column);
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole });
		}
		else if (key.substr(0, 4) == "btfl")
		{
			int level = stoi(key.substr(4));
			rowData->bidTradingFlag[level] = instrumentDataMap_->getInt(key);
			auto column = static_cast<int>(InstrumentColumnHeader::BID_TRADING_FLAG);
			auto curIndex = index(rowData->instrumentIndex, column);
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole, Qt::BackgroundColorRole });
		}
		else if (key.substr(0, 4) == "atfl")
		{
			int level = stoi(key.substr(4));
			rowData->askTradingFlag[level] = instrumentDataMap_->getInt(key);
			auto column = static_cast<int>(InstrumentColumnHeader::ASK_TRADING_FLAG);
			auto curIndex = index(rowData->instrumentIndex, column);
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole, Qt::BackgroundColorRole });
		}
		else if (key.substr(0, 4) == "erid")
		{
			int level = stoi(key.substr(4));
			rowData->errorId[level] = static_cast<ErrorId>(instrumentDataMap_->getInt(key));
			auto column = static_cast<int>(InstrumentColumnHeader::ERROR_ID);
			auto curIndex = index(rowData->instrumentIndex, column);
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole, Qt::BackgroundColorRole });
		}
		else if (key.substr(0, 4) == "sstv")
		{
			int level = stoi(key.substr(4));
			rowData->sensitivity[level] = instrumentDataMap_->getInt(key);
			auto column = static_cast<int>(InstrumentColumnHeader::SENSITIVITY);
			auto curIndex = index(rowData->instrumentIndex, column);
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole, Qt::BackgroundColorRole });
		}
		else if (key.substr(0, 4) == "vobd")
		{
			int level = stoi(key.substr(4));
			rowData->volatilityBidSpread[level] = instrumentDataMap_->getInt(key);
			auto column = static_cast<int>(InstrumentColumnHeader::VOLATILITY_BID_SPREAD);
			auto curIndex = index(rowData->instrumentIndex, column);
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole, Qt::BackgroundColorRole });
		}
		else if (key.substr(0, 4) == "voak")
		{
			int level = stoi(key.substr(4));
			rowData->volatilityAskSpread[level] = instrumentDataMap_->getInt(key);
			auto column = static_cast<int>(InstrumentColumnHeader::VOLATILITY_ASK_SPREAD);
			auto curIndex = index(rowData->instrumentIndex, column);
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole, Qt::BackgroundColorRole });
		}
		else if (key.substr(0, 4) == "bobd")
		{
			int level = stoi(key.substr(4));
			rowData->baseBidSpread[level] = instrumentDataMap_->getInt(key);
			auto column = static_cast<int>(InstrumentColumnHeader::BASEBIDSPREAD);
			auto curIndex = index(rowData->instrumentIndex, column);
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole, Qt::BackgroundColorRole });
		}
		else if (key.substr(0, 4) == "boak")
		{
			int level = stoi(key.substr(4));
			rowData->baseAskSpread[level] = instrumentDataMap_->getInt(key);
			auto column = static_cast<int>(InstrumentColumnHeader::BASEASKSPREAD);
			auto curIndex = index(rowData->instrumentIndex, column);
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole, Qt::BackgroundColorRole });
		}
		else if (key.substr(0, 4) == "thbp")
		{
			int level = stoi(key.substr(4));
			rowData->theoreticalBidPrice[level] = instrumentDataMap_->getInt(key);
			auto column = static_cast<int>(InstrumentColumnHeader::THEORETICAL_BID_PRICE);
			auto marketAskPriceIndex = index(rowData->instrumentIndex, static_cast<int>(InstrumentColumnHeader::MARKET_ASK_PRICE));
			auto curIndex = index(rowData->instrumentIndex, column);
			emit dataChanged(marketAskPriceIndex, marketAskPriceIndex, { Qt::TextColorRole });
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole });
		}
		else if (key.substr(0, 4) == "thap")
		{
			int level = stoi(key.substr(4));
			rowData->theoreticalAskPrice[level] = instrumentDataMap_->getInt(key);
			auto column = static_cast<int>(InstrumentColumnHeader::THEORETICAL_ASK_PRICE);
			auto marketBidPriceIndex = index(rowData->instrumentIndex, static_cast<int>(InstrumentColumnHeader::MARKET_BID_PRICE));
			auto curIndex = index(rowData->instrumentIndex, column);
			emit dataChanged(marketBidPriceIndex, marketBidPriceIndex, { Qt::TextColorRole });
			emit dataChanged(curIndex, curIndex, { Qt::DisplayRole });
		}
		else if (key.substr(0, 4) == "stid")
		{
			int level = stoi(key.substr(4));
			rowData->strategyId[level] = instrumentDataMap_->getInt(key);
		}
	}
}

QList<ExchangeId> InstrumentDataModel::getFutureExchanges()
{
	return _futureTreeMap.keys();
}

QStringList InstrumentDataModel::getFutureUnderlyingsForExchange(ExchangeId exchange_)
{
	if (_futureTreeMap.contains(exchange_))
		return _futureTreeMap[exchange_].keys();
	return QStringList();
}

QVector<QDate> InstrumentDataModel::getFutureExpiryDateForUnderlying(ExchangeId exchange_, const QString &underlying_)
{
	if (_futureTreeMap.contains(exchange_)
		&& _futureTreeMap[exchange_].contains(underlying_))
		return _futureTreeMap[exchange_][underlying_].keys().toVector();
	return QVector<QDate>();
}

std::shared_ptr<InstrumentData> InstrumentDataModel::getFutureInstrumentForExpiry(ExchangeId exchange_, const QString &underlying_, const QDate &date_)
{
	if (_futureTreeMap.contains(exchange_)
		&& _futureTreeMap[exchange_].contains(underlying_)
		&& _futureTreeMap[exchange_][underlying_].contains(date_))
	{
		return _futureTreeMap[exchange_][underlying_][date_];
	}
	return std::shared_ptr<InstrumentData>();
}

QList<ExchangeId> InstrumentDataModel::getExchanges()
{
	return _optionTreeMap.keys();
}

QStringList InstrumentDataModel::getUnderlyingsForExchange(ExchangeId exchange_)
{
	if (_optionTreeMap.contains(exchange_))
		return _optionTreeMap[exchange_].keys();
	return QStringList();
}

QVector<QDate> InstrumentDataModel::getExpiryDateForUnderlying(ExchangeId exchange_, const QString &underlying_)
{
	if (_optionTreeMap.contains(exchange_) && _optionTreeMap[exchange_].contains(underlying_))
		return _optionTreeMap[exchange_][underlying_].keys().toVector();
	return QVector<QDate>();
}

//  [6/8/2020 liujl5]
QVector<QDate> InstrumentDataModel::getContinuousExpiryDateForUnderlying(ExchangeId exchangeId_, const QString &underlying_) {
	QVector<QDate> respondingDates;
	if (_optionTreeMap.contains(exchangeId_) && _optionTreeMap[exchangeId_].contains(underlying_)) {
		for (auto expiry: _optionTreeMap[exchangeId_][underlying_].keys())
		{ 
			bool isRespond = true;
			for (auto &strike : _optionTreeMap[exchangeId_][underlying_][expiry]) {
				for (auto &multiplier : strike) {
					if (auto _instrumentData = multiplier.first) {
						//std::shared_ptr<InstrumentData> ;
						if (!_instrumentData->isResponding)
						{
							isRespond = false;
							break;
						} 
					}
					if (auto _instrumentData = multiplier.second) {
						if (!_instrumentData->isResponding)
						{
							isRespond = false;
							break;
						} 
					}
				}
				if (!isRespond)
				{
					break;
				} 
			}

			// 只要有一个isResponding为false，就是持续询价
			if (!isRespond)
			{
				respondingDates.push_back(expiry);
			}
			
		}
		 
	}  
	return respondingDates;
}
// 判断是否为非持续询价 [6/8/2020 liujl5]
bool InstrumentDataModel::isNonContinuousExpiryDate(ExchangeId exchangeId_
	, const QString &underlying_, const QDate& expiry) {

	bool isRespond = true;
	for (auto &strike : _optionTreeMap[exchangeId_][underlying_][expiry]) {
		for (auto &multiplier : strike) {
			if (auto _instrumentData = multiplier.first) {
				//std::shared_ptr<InstrumentData> ;
				if (!_instrumentData->isResponding)
				{
					isRespond = false;
					break;
				}
			}
			if (auto _instrumentData = multiplier.second) {
				if (!_instrumentData->isResponding)
				{
					isRespond = false;
					break;
				}
			}
		}
		if (!isRespond)
		{
			break;
		}
	}
	return isRespond;
}

QVector<double> InstrumentDataModel::getStrikesForExpiry(ExchangeId exchangeId_, const QString &underlying_, const QDate &expiry_)
{
	QVector<double> res;
	if (auto it = _optionTreeMap.find(exchangeId_); it != _optionTreeMap.end())
	{
		auto& underlyings = it.value();
		if (auto it = underlyings.find(underlying_); it != underlyings.end())
		{
			auto& expirys = it.value();
			if (auto it = expirys.find(expiry_); it != expirys.end())
			{
				auto& strikes = it.value();
				if (strikes.begin()->begin()->first == Q_NULLPTR)
				{
					return res;
				}
				double multiplier = strikes.begin()->begin()->first->minTickMultiplier;
				for (auto strike : strikes.keys())
				{
					res.push_back(strike / multiplier);
				}
			}
		}
	}
	return res;
}

QVector<std::pair<std::shared_ptr<InstrumentData>, std::shared_ptr<InstrumentData>>> InstrumentDataModel::getInstrumentForExpiry(ExchangeId exchange_, const QString &underlying_, const QDate &date_)
{
	QVector<std::pair<std::shared_ptr<InstrumentData>, std::shared_ptr<InstrumentData>>> result;
	if (_optionTreeMap.contains(exchange_) && _optionTreeMap[exchange_].contains(underlying_) && _optionTreeMap[exchange_][underlying_].contains(date_))
	{
		for (auto &multiplier : _optionTreeMap[exchange_][underlying_][date_].keys())
		{
			for (auto &strike : _optionTreeMap[exchange_][underlying_][date_][multiplier])
				result.push_back(strike);
		}
	}
	return result;
}

QPolygonF InstrumentDataModel::volatilitySnapShot(ExchangeId exchange_, const QString &underlying_, const QString &expiry_, double strike_)
{
	return _volatilitySnapShotCache[exchange_][underlying_][expiry_][strike_];
}

QPolygonF InstrumentDataModel::impliedVolSnapShot(ExchangeId exchange_, const QString &underlying_, const QString &expiry_, double strike_)
{
	return _volatilityImpliedVolCache[exchange_][underlying_][expiry_][strike_];
}

QPolygonF InstrumentDataModel::baseOffsetSnapShot(ExchangeId exchange_, const QString &underlying_, const QString &expiry_)
{
	return _baseOffsetSnapShotCache[exchange_][underlying_][expiry_];
}

void InstrumentDataModel::setLevel(int level_)
{
	beginResetModel();
	for (auto instrument : _data)
	{
		instrument->currentLevel = level_;
	}
	_level = level_;
	endResetModel();
}

void InstrumentDataModel::cleanupExpiredInstruments(QDate currentDate_)
{
	unique_ptr<MapMessage> message(_session->createMapMessage());
	message->setByteProperty("Group", (int)MessageGroup::INSTRUMENT);
	message->setByteProperty("Type", CLEANUP_EXPIRIED_INSTRUMENTS);
	message->setLong("crdt", dateToLong(currentDate_));
	_producer->send(message.get());
}

void InstrumentDataModel::onDeleteInstrument(std::shared_ptr<cms::MapMessage>  message_)
{
	QVector<int> indexes;
	auto& abnormalNotice = AbnormalNoticeDataModel::getInstance();
	beginResetModel();
	for (auto name : message_->getMapNames())
	{
		auto instrumentId = QString::fromStdString(message_->getString(name));
		auto pInstrument = _dataMap[instrumentId];
		auto &underlyings = _optionTreeMap[pInstrument->exchangeId];
		auto &expiryDates = underlyings[pInstrument->underlyingId];
		auto &strikes = expiryDates[pInstrument->expiryDate];
		auto &multipliers = strikes[pInstrument->strike];
		auto &pair = multipliers[pInstrument->multiplier];
		if (pInstrument->kind == CallPut::CALL)
		{
			pair.first.reset();
		}
		else
		{
			pair.second.reset();
		}
		if (!pair.first && !pair.second)
		{
			multipliers.remove(pInstrument->multiplier);
		}
		if (multipliers.empty())
		{
			strikes.remove(pInstrument->strike);
		}
		if (strikes.empty())
		{
			expiryDates.remove(pInstrument->expiryDate);
		}
		if (expiryDates.empty())
		{
			underlyings.remove(pInstrument->underlyingId);
		}
		if (underlyings.empty())
		{
			_optionTreeMap.remove(pInstrument->exchangeId);
		}
		indexes.push_back(pInstrument->instrumentIndex);
		_dataMap.remove(instrumentId);
		abnormalNotice.deleteIns(instrumentId);
	}
	qSort(indexes);
	for (auto it = indexes.rbegin(); it != indexes.rend(); ++it)
	{
		_data.remove(*it);
	}
	int index = 0;
	for (auto pInstrument : _data)
	{
		pInstrument->instrumentIndex = index++;
	}
	endResetModel();
}

void InstrumentDataModel::initializeColor()
{
	QSettings settings(CONFIG_FILE_PATH, QSettings::IniFormat);
	int size = settings.beginReadArray("InstrumentDataModel/colors");
	for (int i = 0; i < columnCount(); ++i)
	{
		settings.setArrayIndex(i);
		QColor textColor = settings.value("text", QColor(Qt::black)).value<QColor>();
		QColor backgroundColor = settings.value("background", QColor(240, 240, 240)).value<QColor>();
		_columnColor.push_back({ textColor, backgroundColor });
	}
	settings.endArray();
	_writefile_flag = settings.value("InstrumentDataModel/WriteFileFlag",false).toBool();
 
}

void InstrumentDataModel::setTextColorByColumn(int column_, QColor color_)
{
	_columnColor[column_].first = color_;
	emit dataChanged(index(0, column_), index(rowCount() - 1, column_), { Qt::TextColorRole });
	QSettings settings(CONFIG_FILE_PATH, QSettings::IniFormat);
	settings.beginWriteArray("InstrumentDataModel/colors");
	settings.setArrayIndex(column_);
	settings.setValue("text", color_);
	settings.endArray();
}
void InstrumentDataModel::setBackgroundColorByColumn(int column_, QColor color_)
{
	_columnColor[column_].second = color_;
	switch (static_cast<InstrumentColumnHeader>(column_))
	{
	case InstrumentColumnHeader::MARKET_BID_PRICE:
		for (auto pInstrument : _data)
		{
			pInstrument->pMarketDataColorHandler->bidPriceColor = color_;
		}
		break;
	case InstrumentColumnHeader::MARKET_ASK_PRICE:
		for (auto pInstrument : _data)
		{
			pInstrument->pMarketDataColorHandler->askPriceColor = color_;
		}
		break;
	case InstrumentColumnHeader::MARKET_BID_VOLUME:
		for (auto pInstrument : _data)
		{
			pInstrument->pMarketDataColorHandler->bidVolumeColor = color_;
		}
		break;
	case InstrumentColumnHeader::MARKET_ASK_VOLUME:
		for (auto pInstrument : _data)
		{
			pInstrument->pMarketDataColorHandler->askVolumeColor = color_;
		}
		break;

	case InstrumentColumnHeader::MARKET_BID_PRICE2:
		for (auto pInstrument : _data)
		{
			pInstrument->pMarketDataColorHandler->bidPrice2Color = color_;
		}
		break;
	case InstrumentColumnHeader::MARKET_ASK_PRICE2:
		for (auto pInstrument : _data)
		{
			pInstrument->pMarketDataColorHandler->askPrice2Color = color_;
		}
		break;
	case InstrumentColumnHeader::MARKET_BID_VOLUME2:
		for (auto pInstrument : _data)
		{
			pInstrument->pMarketDataColorHandler->bidVolume2Color = color_;
		}
		break;
	case InstrumentColumnHeader::MARKET_ASK_VOLUME2:
		for (auto pInstrument : _data)
		{
			pInstrument->pMarketDataColorHandler->askVolume2Color = color_;
		}
		break;

	case InstrumentColumnHeader::MARKET_BID_PRICE3:
		for (auto pInstrument : _data)
		{
			pInstrument->pMarketDataColorHandler->bidPrice3Color = color_;
		}
		break;
	case InstrumentColumnHeader::MARKET_ASK_PRICE3:
		for (auto pInstrument : _data)
		{
			pInstrument->pMarketDataColorHandler->askPrice3Color = color_;
		}
		break;
	case InstrumentColumnHeader::MARKET_BID_VOLUME3:
		for (auto pInstrument : _data)
		{
			pInstrument->pMarketDataColorHandler->bidVolume3Color = color_;
		}
		break;
	case InstrumentColumnHeader::MARKET_ASK_VOLUME3:
		for (auto pInstrument : _data)
		{
			pInstrument->pMarketDataColorHandler->askVolume3Color = color_;
		}
		break;

	case InstrumentColumnHeader::MARKET_BID_PRICE4:
		for (auto pInstrument : _data)
		{
			pInstrument->pMarketDataColorHandler->bidPrice4Color = color_;
		}
		break;
	case InstrumentColumnHeader::MARKET_ASK_PRICE4:
		for (auto pInstrument : _data)
		{
			pInstrument->pMarketDataColorHandler->askPrice4Color = color_;
		}
		break;
	case InstrumentColumnHeader::MARKET_BID_VOLUME4:
		for (auto pInstrument : _data)
		{
			pInstrument->pMarketDataColorHandler->bidVolume4Color = color_;
		}
		break;
	case InstrumentColumnHeader::MARKET_ASK_VOLUME4:
		for (auto pInstrument : _data)
		{
			pInstrument->pMarketDataColorHandler->askVolume4Color = color_;
		}
		break;

	case InstrumentColumnHeader::MARKET_BID_PRICE5:
		for (auto pInstrument : _data)
		{
			pInstrument->pMarketDataColorHandler->bidPrice5Color = color_;
		}
		break;
	case InstrumentColumnHeader::MARKET_ASK_PRICE5:
		for (auto pInstrument : _data)
		{
			pInstrument->pMarketDataColorHandler->askPrice5Color = color_;
		}
		break;
	case InstrumentColumnHeader::MARKET_BID_VOLUME5:
		for (auto pInstrument : _data)
		{
			pInstrument->pMarketDataColorHandler->bidVolume5Color = color_;
		}
		break;
	case InstrumentColumnHeader::MARKET_ASK_VOLUME5:
		for (auto pInstrument : _data)
		{
			pInstrument->pMarketDataColorHandler->askVolume5Color = color_;
		}
		break;

	case InstrumentColumnHeader::MARKET_VOLUME:
		for (auto pInstrument : _data)
		{
			pInstrument->pMarketDataColorHandler->marketVolumeColor = color_;
		}
		break;
	default:
		break;
	}
	emit dataChanged(index(0, column_), index(rowCount() - 1, column_), { Qt::BackgroundColorRole });
	QSettings settings(CONFIG_FILE_PATH, QSettings::IniFormat);
	settings.beginWriteArray("InstrumentDataModel/colors");
	settings.setArrayIndex(column_);
	settings.setValue("background", color_);
	settings.endArray();
}

inline
QColor InstrumentDataModel::getTextColorByColumn(int column_) const
{
	return _columnColor[column_].first;
}

inline
QColor InstrumentDataModel::getBackgroundColorByColumn(int column_) const
{
	return _columnColor[column_].second;
}

void InstrumentDataModel::excludeStrikeFromCurveFitting(ExchangeId exchangeId_, QString const& underlying_, QDate const& expiryDate_, double strike_, bool isExcluded_)
{
	Q_ASSERT(_optionTreeMap.contains(exchangeId_));
	auto& underlyingMap = _optionTreeMap[exchangeId_];
	Q_ASSERT(underlyingMap.contains(underlying_));
	auto& expiryMap = underlyingMap[underlying_];
	Q_ASSERT(expiryMap.contains(expiryDate_));
	auto& strikeMap = expiryMap[expiryDate_];
	Q_ASSERT(!strikeMap.empty());
	int multiplier = strikeMap.begin()->begin()->first->minTickMultiplier;
	int strike = strike_ * multiplier;
	Q_ASSERT(strikeMap.contains(strike));
	auto& multiplierMap = strikeMap[strike];


	for (auto instrumentPair : multiplierMap)
	{
		unique_ptr<MapMessage> message(_session->createMapMessage());
		message->setByteProperty("Group", (int)MessageGroup::INSTRUMENT);
		message->setByteProperty("Type", ASYNC_UPDATE_INSTRUMENT);
		message->setString("inid", instrumentPair.first->instrumentId.toStdString());
		message->setBoolean("exft", isExcluded_);
		_producer->send(message.get());

		message.reset(_session->createMapMessage());
		message->setByteProperty("Group", (int)MessageGroup::INSTRUMENT);
		message->setByteProperty("Type", ASYNC_UPDATE_INSTRUMENT);
		message->setString("inid", instrumentPair.second->instrumentId.toStdString());
		message->setBoolean("exft", isExcluded_);
		_producer->send(message.get());
	}
}

inline
bool InstrumentDataModel::isNeabyMonth(int month_, ExchangeId exchangeId_)
{
	auto currentMonth = TradingTimeManager::getInstance().getExchangeTime(exchangeId_).date().month();
	return (month_ - currentMonth) % 12 < 2;
}

inline
bool InstrumentDataModel::isLatestMonth(QDate expiryDate_, ExchangeId exchangeId_)
{
	auto currentDate = TradingTimeManager::getInstance().getExchangeTime(exchangeId_).date();
	return currentDate.daysTo(expiryDate_) < 28;
}

inline
QString InstrumentDataModel::getMidSeperatorText(std::shared_ptr<InstrumentData> pInstrument_)
{
	QString formatedString("%1 %2");
	auto strike = static_cast<double>(pInstrument_->strike) / pInstrument_->minTickMultiplier;
	switch (pInstrument_->expiryDate.month())
	{
	case 1:
		return formatedString.arg("Jan").arg(strike);
	case 2:
		return formatedString.arg("Feb").arg(strike);
	case 3:
		return formatedString.arg("Mar").arg(strike);
	case 4:
		return formatedString.arg("Apr").arg(strike);
	case 5:
		return formatedString.arg("May").arg(strike);
	case 6:
		return formatedString.arg("Jun").arg(strike);
	case 7:
		return formatedString.arg("Jul").arg(strike);
	case 8:
		return formatedString.arg("Aug").arg(strike);
	case 9:
		return formatedString.arg("Sep").arg(strike);
	case 10:
		return formatedString.arg("Oct").arg(strike);
	case 11:
		return formatedString.arg("Nov").arg(strike);
	case 12:
		return formatedString.arg("Dec").arg(strike);
	default:
		return "";
	}
}

inline
QColor InstrumentDataModel::getMidSeperatorColor(std::shared_ptr<InstrumentData> pInstrument_)
{
	switch (pInstrument_->expiryDate.month())
	{
	case 1:
		return QColor(255, 250, 250);
	case 2:
		return QColor(240, 255, 240);
	case 3:
		return QColor(100, 149, 237);
	case 4:
		return QColor(152, 251, 152);
	case 5:
		return QColor(255, 250, 250);
	case 6:
		return QColor(218, 112, 214);
	case 7:
		return QColor(131, 111, 255);
	case 8:
		return QColor(30, 144, 255);
	case 9:
		return QColor(0, 255, 127);
	case 10:
		return QColor(255, 193, 193);
	case 11:
		return QColor(255, 165, 79);
	case 12:
		return QColor(171, 130, 255);
	default:
		return QColor(255, 255, 255);
	};
}

std::optional<double> InstrumentDataModel::getImpliedVolForStrike(ExchangeId exchange_, const QString &underlying_, const QDate &date_, double strike_)
{
	if (auto it = _optionTreeMap.find(exchange_); it != _optionTreeMap.end())
	{
		auto& underlyings = it.value();
		if (auto it = underlyings.find(underlying_); it != underlyings.end())
		{
			auto& expiryDates = it.value();
			if (auto it = expiryDates.find(date_); it != expiryDates.end())
			{
				auto& strikes = it.value(); 
				if (strikes.empty()) return nullopt;
				auto& temp = strikes.begin()->begin()->first;
				if (temp.get() == Q_NULLPTR)
				{  
					// 已经删了CALL or PUT
					return nullopt;
				}
				int multiplier = temp->minTickMultiplier;
				int strike = strike_ * multiplier;
				if (auto it = strikes.find(strike); it != strikes.end())
				{
					QVector<double> sigmas;
					for (auto callPutPair : it.value())
					{
						QVector<double> sigmaForMultiplier;
						auto pCall = callPutPair.first;
						auto pPut = callPutPair.second;
						if (pCall && pPut)
						{
							if (pCall->marketBidVolume != 0)
								sigmaForMultiplier.push_back(pCall->bidImpliedVolatility);
							else
								sigmaForMultiplier.push_back(0);
							if (pCall->marketAskVolume != 0)
								sigmaForMultiplier.push_back(pCall->askImpliedVolatility);
							else
								sigmaForMultiplier.push_back(numeric_limits<double>::max());
							if (pPut->marketBidVolume != 0)
								sigmaForMultiplier.push_back(pPut->bidImpliedVolatility);
							else
								sigmaForMultiplier.push_back(0);
							if (pPut->marketAskVolume != 0)
								sigmaForMultiplier.push_back(pPut->askImpliedVolatility);
							else
								sigmaForMultiplier.push_back(numeric_limits<double>::max());
							qSort(sigmaForMultiplier);
							sigmas.push_back((sigmaForMultiplier[1] + sigmaForMultiplier[2]) / 2);
						}
					}
					if (sigmas.size() == 0) return nullopt;
					qSort(sigmas);
					return (sigmas[sigmas.size() / 2] + sigmas[(sigmas.size() - 1) / 2]) / 2;
				}
			}
		}
	}
	return nullopt;
}
