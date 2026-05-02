#include "ObligationStaterModel.h"
#include "TradeDataModel.h"
#include "InstrumentDataModel.h"
#include "QuoteRequestDataModel.h"
#include "OptionPricingUtilities.h"
#include "AbnormalNoticeDataModel.h"
#include "Functions.h"

using namespace std;

const QMap<ObligationColumn, QString> ObligationColumnHeaders
{
	{ ObligationColumn::ID, "" },
	{ ObligationColumn::OBLIGATION_PERCENT, "瞬时连续义务" },
	{ ObligationColumn::SELF_SPREAD_RATIO, "我方价差" },
	{ ObligationColumn::MARKET_SPREAD_RATIO, "市场价差" },
	{ ObligationColumn::RESPONSED_RATIO, "回应比例" },
	{ ObligationColumn::SELF_TRADE_TO_MARKET_RATIO, "成交占比" },
	{ ObligationColumn::SELF_TRADE_TO_ORDER_RATIO, "成交委托比" },
	{ ObligationColumn::QUOTE_TIME_RATIO, "连续义务时间" },
	{ ObligationColumn::TOTAL_ORDER_CANCELED_NUM, "撤单数" },
	{ ObligationColumn::TOTAL_ORDER_SEND_NUM, "报单数" },
	{ ObligationColumn::SELF_ORDER_SENT_NUM, "委托数" },
	{ ObligationColumn::POSITION_STAT, "权利/义务仓" },
	{ ObligationColumn::BEST_PRICE_RATIO, "我方最好价占比" },
	{ ObligationColumn::TOTAL_ORDER_SENT_SPEED, "报单流速/s" },
	{ ObligationColumn::LONG_SHORT_STAT, "多/空仓" },
};

void ObligationData::add(const ObligationData& rhs)
{
	selfTradedVolumeToday += rhs.selfTradedVolumeToday;
	marketVolume += rhs.marketVolume;
	totalOrderCanceledCount += rhs.totalOrderCanceledCount;
	totalOrderSentCount += rhs.totalOrderSentCount;
	selfOrderSentVolume += rhs.selfOrderSentVolume;
	responsedQuoteRequest += rhs.responsedQuoteRequest;
	totalQuoteRequest += rhs.totalQuoteRequest;
	rightPosition += rhs.rightPosition;
	obligationPosition += rhs.obligationPosition;
	longPosition += rhs.longPosition;
	shortPosition += rhs.shortPosition;

	quoteTimeRatioSum += rhs.quoteTimeRatioSum;
	quoteTimeRatioCount += rhs.quoteTimeRatioCount;
	numOfObligatedContracts += rhs.numOfObligatedContracts;
	numOfBestPriceSides += rhs.numOfBestPriceSides;
	numOfObligatedSides += rhs.numOfObligatedSides;
	numOfQuotingContracts += rhs.numOfQuotingContracts;
	numOfSelfSpreadCalcContracts += rhs.numOfSelfSpreadCalcContracts;
	selfSpreadRatioSum += rhs.selfSpreadRatioSum;
	numOfMarketSpreadCalcContracts += rhs.numOfMarketSpreadCalcContracts;
	marketSpreadRatioSum += rhs.marketSpreadRatioSum;
	marketSpreadRatioCount += rhs.marketSpreadRatioCount;

	freshTime = rhs.freshTime;
}

void ObligationData::calcRatios()
{
	if (totalQuoteRequest) responsedRatio = (double)responsedQuoteRequest / totalQuoteRequest;
	if (quoteTimeRatioCount) quoteTimeRatio = quoteTimeRatioSum / quoteTimeRatioCount;
	if (numOfSelfSpreadCalcContracts) selfSpreadRatio = selfSpreadRatioSum / numOfSelfSpreadCalcContracts;
	if (numOfMarketSpreadCalcContracts) marketSpreadRatio = marketSpreadRatioSum / numOfMarketSpreadCalcContracts;
	if (numOfQuotingContracts) obligationPercent = (double)numOfSelfSpreadCalcContracts / numOfQuotingContracts;
	if (numOfObligatedSides) bestPricePercent = (double)numOfBestPriceSides / numOfObligatedSides;
	if (marketVolume) selfTradeToMarketRatio = (double)selfTradedVolumeToday / marketVolume;
	if (selfOrderSentVolume) selfTradeToOrderRatio = (double)selfTradedVolumeToday / selfOrderSentVolume;
}

void ObligationData::calcSpeeds(const ObligationData& oldData)
{
	double periodMilliSecond = oldData.freshTime.msecsTo(freshTime);

	int orderSentCount = totalOrderSentCount - oldData.totalOrderSentCount;
	if (periodMilliSecond > 0 && orderSentCount > 0)
	{
		totalOrderSentSpeed = orderSentCount / periodMilliSecond * 1000;
	}
	else
	{
		totalOrderSentSpeed = 0;
	}
}

QString ObligationData::getLog()
{
	QString log = LOG_DATA_DELIMINATOR;

	if (obligationPercent)
		log += getFixLengthString(QString::number(*obligationPercent * 100, 'f', 2) + "%(" + QString::number(numOfSelfSpreadCalcContracts) + "/" + QString::number(numOfQuotingContracts) + ")", 24, Qt::AlignRight);
	else
		log += getFixLengthString("nan", 24, Qt::AlignRight);
	log += LOG_DATA_DELIMINATOR;

	if (bestPricePercent)
		log += getFixLengthString(QString::number(*bestPricePercent * 100, 'f', 2) + "%(" + QString::number(numOfBestPriceSides) + "/" + QString::number(numOfObligatedSides) + ")", 24, Qt::AlignRight);
	else
		log += getFixLengthString("nan", 24, Qt::AlignRight);
	log += LOG_DATA_DELIMINATOR;

	if (selfSpreadRatio)
		log += getFixLengthString(QString::number(*selfSpreadRatio * 100, 'f', 2) + "%", 8, Qt::AlignRight);
	else
		log += getFixLengthString("nan", 8, Qt::AlignRight);
	log += LOG_DATA_DELIMINATOR;

	if (marketSpreadRatio)
		log += getFixLengthString(QString::number(*marketSpreadRatio * 100, 'f', 2) + "%", 8, Qt::AlignRight);
	else
		log += getFixLengthString("nan", 8, Qt::AlignRight);
	log += LOG_DATA_DELIMINATOR;

	if (responsedRatio)
		log += getFixLengthString(QString::number(*responsedRatio * 100, 'f', 2) + "%(" + QString::number(responsedQuoteRequest) + "/" + QString::number(totalQuoteRequest) + ")", 24, Qt::AlignRight);
	else
		log += getFixLengthString("nan", 24, Qt::AlignRight);
	log += LOG_DATA_DELIMINATOR;

	if (selfTradeToMarketRatio)
		log += getFixLengthString(QString::number(*selfTradeToMarketRatio * 100, 'f', 2) + "%(" + QString::number(selfTradedVolumeToday) + "/" + QString::number(marketVolume) + ")", 24, Qt::AlignRight);
	else
		log += getFixLengthString("nan", 24, Qt::AlignRight);
	log += LOG_DATA_DELIMINATOR;

	if (selfTradeToOrderRatio)
		log += getFixLengthString(QString::number(*selfTradeToOrderRatio * 100, 'f', 2) + "%(" + QString::number(selfTradedVolumeToday) + "/" + QString::number(selfOrderSentVolume) + ")", 24, Qt::AlignRight);
	else
		log += getFixLengthString("nan", 24, Qt::AlignRight);
	log += LOG_DATA_DELIMINATOR;

	if (quoteTimeRatio)
		log += getFixLengthString(QString::number(*quoteTimeRatio * 100, 'f', 2) + "%", 12, Qt::AlignRight);
	else
		log += getFixLengthString("nan", 12, Qt::AlignRight);
	log += LOG_DATA_DELIMINATOR;

	log += getFixLengthString(QString::number(totalOrderCanceledCount), 8, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
	log += getFixLengthString(QString::number(totalOrderSentCount), 8, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
	log += getFixLengthString(QString::number(selfOrderSentVolume), 8, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
	log += getFixLengthString(QString::number(rightPosition) + "/" + QString::number(obligationPosition), 24, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
	log += getFixLengthString(QString::number(longPosition) + "/" + QString::number(shortPosition), 24, Qt::AlignRight) + LOG_DATA_DELIMINATOR;

	return log;
}

void TreeItem<ObligationData>::childSort()
{
	auto lessThan = [](TreeItem<ObligationData> *left, TreeItem<ObligationData> *right)
	{
		if (left->data().type != right->data().type)
			return left->data().type < right->data().type;
		switch (left->data().type)
		{
		case ObligationData::Type::EXCHANGE:
			return left->data().exchangeId < right->data().exchangeId;
		case ObligationData::Type::UNDERLYING:
			return left->data().underlyingId < right->data().underlyingId;
		case ObligationData::Type::EXPIRY:
			return left->data().expiryDate < right->data().expiryDate;
		default:
			return false;
		}
		return false;
	};
	qSort(_childItems.begin(), _childItems.end(), lessThan);
}

ObligationStaterModel::ObligationStaterModel(QObject *parent) : QAbstractItemModel(parent)
{
	initializeColor();

	_data = new TreeItem<ObligationData>(ObligationData());

	_statTimer = new QTimer(this);
	_statTimer->setInterval(1000);//此数可调，不宜太频繁，1s量级较好
	connect(_statTimer, &QTimer::timeout, this, &ObligationStaterModel::recalc);
	_statTimer->start();

	auto instrumentDataModel = &InstrumentDataModel::getInstance();
	connect(instrumentDataModel, &InstrumentDataModel::modelReset, this, &ObligationStaterModel::rebuildStatTree);
	connect(instrumentDataModel, &InstrumentDataModel::rowsInserted, this, &ObligationStaterModel::rebuildStatTree);
	connect(instrumentDataModel, &InstrumentDataModel::rowsRemoved, this, &ObligationStaterModel::rebuildStatTree);
	connect(instrumentDataModel, &InstrumentDataModel::respondingdChanged, this, &ObligationStaterModel::rebuildStatTree);
}

QModelIndex ObligationStaterModel::index(int row, int column, const QModelIndex &parent) const
{
	if (!hasIndex(row, column, parent))
		return QModelIndex();

	TreeItem<ObligationData> *parentItem;

	if (!parent.isValid())
		parentItem = _data;
	else
		parentItem = static_cast<TreeItem<ObligationData>*>(parent.internalPointer());

	TreeItem<ObligationData> *childItem = parentItem->child(row);
	if (childItem)
	{
		auto modelIndex = createIndex(row, column, childItem);
		childItem->setStartIndex(modelIndex);
		childItem->setEndIndex(modelIndex);
		return modelIndex;
	}
	else
		return QModelIndex();
}

QModelIndex ObligationStaterModel::parent(const QModelIndex &index) const
{
	if (!index.isValid())
		return QModelIndex();

	TreeItem<ObligationData> *childItem = static_cast<TreeItem<ObligationData>*>(index.internalPointer());
	TreeItem<ObligationData> *parentItem = childItem->parentItem();

	if (parentItem == _data)
		return QModelIndex();

	return createIndex(parentItem->row(), 0, parentItem);
}

int ObligationStaterModel::rowCount(const QModelIndex &parent) const
{
	TreeItem<ObligationData> *parentItem;
	if (parent.column() > 0)
		return 0;

	if (!parent.isValid())
		parentItem = _data;
	else
		parentItem = static_cast<TreeItem<ObligationData>*>(parent.internalPointer());

	return parentItem->childCount();
}

int ObligationStaterModel::columnCount(const QModelIndex &parent) const
{
	return static_cast<int>(ObligationColumn::COUNT);
}

Qt::ItemFlags ObligationStaterModel::flags(const QModelIndex &index) const
{
	if (!index.isValid())
		return 0;
	return QAbstractItemModel::flags(index);
}

QVariant ObligationStaterModel::headerData(int section, Qt::Orientation orientation, int role) const
{
	if (orientation == Qt::Horizontal && role == Qt::DisplayRole)
	{
		if (section < 0 || section >= static_cast<int>(ObligationColumn::COUNT))
			return QVariant();
		return ObligationColumnHeaders[static_cast<ObligationColumn>(section)];
	}
	return QVariant();
}

bool ObligationStaterModel::hasChildren(const QModelIndex &parent) const
{
	if (!parent.isValid())
		return true;
	return rowCount(parent) != 0;
}

void ObligationStaterModel::initializeColor()
{
	QSettings settings(CONFIG_FILE_PATH, QSettings::IniFormat);
	int size = settings.beginReadArray("ObligationStaterModel/colors");
	for (int i = 0; i < columnCount(); ++i)
	{
		settings.setArrayIndex(i);
		QColor textColor = settings.value("text", QColor(Qt::black)).value<QColor>();
		QColor backgroundColor = settings.value("background", QColor(240, 240, 240)).value<QColor>();
		_columnColor.push_back({ textColor, backgroundColor });
	}
	settings.endArray();
}

void ObligationStaterModel::setTextColorByColumn(int column_, QColor color_)
{
	_columnColor[column_].first = color_;
	emit dataChanged(index(0, column_), index(rowCount() - 1, column_), { Qt::TextColorRole });
	QSettings settings(CONFIG_FILE_PATH, QSettings::IniFormat);
	settings.beginWriteArray("ObligationStaterModel/colors");
	settings.setArrayIndex(column_);
	settings.setValue("text", color_);
	settings.endArray();
}

void ObligationStaterModel::setBackgroundColorByColumn(int column_, QColor color_)
{
	_columnColor[column_].second = color_;
	emit dataChanged(index(0, column_), index(rowCount() - 1, column_), { Qt::BackgroundColorRole });
	QSettings settings(CONFIG_FILE_PATH, QSettings::IniFormat);
	settings.beginWriteArray("ObligationStaterModel/colors");
	settings.setArrayIndex(column_);
	settings.setValue("background", color_);
	settings.endArray();
}

inline
QColor ObligationStaterModel::getTextColorByColumn(int column_) const
{
	return _columnColor[column_].first;
}

inline
QColor ObligationStaterModel::getBackgroundColorByColumn(int column_) const
{
	return _columnColor[column_].second;
}

QList<QString> ObligationStaterModel::getColumnHeaders()
{
	return ObligationColumnHeaders.values();
}

QVariant ObligationStaterModel::data(const QModelIndex &index, int role) const
{
	if (!index.isValid())
		return QVariant();

	TreeItem<ObligationData> *item = static_cast<TreeItem<ObligationData>*>(index.internalPointer());
	auto data = item->data();

	switch (role)
	{
	case Qt::DisplayRole:
		switch (static_cast<ObligationColumn>(index.column()))
		{
		case ObligationColumn::ID:
			if (data.type == ObligationData::Type::EXCHANGE)
				return ExchangeIdText[data.exchangeId];
			else if (data.type == ObligationData::Type::UNDERLYING)
				return data.underlyingId;
			else if (data.type == ObligationData::Type::EXPIRY)
				return data.expiryDate.toString("yyyy-MM-dd");
			else if (data.type == ObligationData::Type::RESPONDINGS)
				return tr("<Respondings>"); 
			break;
		case ObligationColumn::OBLIGATION_PERCENT:
			if (data.obligationPercent)
				return QString::number(*data.obligationPercent * 100, 'f', 2) + "%(" + QString::number(data.numOfSelfSpreadCalcContracts) + "/" + QString::number(data.numOfQuotingContracts) + ")";
			else
				return "nan";
		case ObligationColumn::BEST_PRICE_RATIO:
			if (data.bestPricePercent)
				return QString::number(*data.bestPricePercent * 100, 'f', 2) + "%(" + QString::number(data.numOfBestPriceSides) + "/" + QString::number(data.numOfObligatedSides) + ")";
			else
				return "nan";
		case ObligationColumn::SELF_SPREAD_RATIO:
			if (data.selfSpreadRatio)
				return QString::number(*data.selfSpreadRatio * 100, 'f', 2) + "%";
			else
				return "nan";
		case ObligationColumn::MARKET_SPREAD_RATIO:
			if (data.marketSpreadRatio)
				return QString::number(*data.marketSpreadRatio * 100, 'f', 2) + "%";
			else
				return "nan";
		case ObligationColumn::RESPONSED_RATIO:
			if (data.responsedRatio)
				return QString::number(*data.responsedRatio * 100, 'f', 2) + "%(" + QString::number(data.responsedQuoteRequest) + "/" + QString::number(data.totalQuoteRequest) + ")";
			else
				return "nan";
		case ObligationColumn::SELF_TRADE_TO_MARKET_RATIO:
			if (data.selfTradeToMarketRatio)
			{
				if (_detailMode)
					return QString::number(*data.selfTradeToMarketRatio * 100, 'f', 2) + "%(" + QString::number(data.selfTradedVolumeToday) + "/" + QString::number(data.marketVolume) + ")";
				else
					return QString::number(*data.selfTradeToMarketRatio * 100, 'f', 2) + "%";
			}
			else
				return "nan";
		case ObligationColumn::SELF_TRADE_TO_ORDER_RATIO:
			if (data.selfTradeToOrderRatio)
			{
				if (_detailMode)
					return QString::number(*data.selfTradeToOrderRatio * 100, 'f', 2) + "%(" + QString::number(data.selfTradedVolumeToday) + "/" + QString::number(data.selfOrderSentVolume) + ")";
				else
					return QString::number(*data.selfTradeToOrderRatio * 100, 'f', 2) + "%";
			}
			else
				return "nan";
		case ObligationColumn::QUOTE_TIME_RATIO:
			if (data.quoteTimeRatio)
				return QString::number(*data.quoteTimeRatio * 100, 'f', 2) + "%";
			else
				return "nan";
		case ObligationColumn::TOTAL_ORDER_CANCELED_NUM:
			return data.totalOrderCanceledCount;
		case ObligationColumn::TOTAL_ORDER_SEND_NUM:
			return data.totalOrderSentCount;
		case ObligationColumn::SELF_ORDER_SENT_NUM:
			return data.selfOrderSentVolume;
		case ObligationColumn::POSITION_STAT:
			return QString::number(data.rightPosition) + "/" + QString::number(data.obligationPosition);
		case ObligationColumn::TOTAL_ORDER_SENT_SPEED:
			return QString::number(data.totalOrderSentSpeed, 'f', 2);
		case ObligationColumn::LONG_SHORT_STAT:
			return QString::number(data.longPosition) + "/" + QString::number(data.shortPosition);
		default:
			return QVariant();
		}
		break;
	case Qt::TextAlignmentRole:
	{
		switch (static_cast<ObligationColumn>(index.column()))
		{
		case ObligationColumn::POSITION_STAT:
		case ObligationColumn::LONG_SHORT_STAT:
			return Qt::AlignCenter;
		default:
			return Qt::AlignLeft;
		}
	}
	case Qt::TextColorRole:
		switch (static_cast<ObligationColumn>(index.column()))
		{
		case ObligationColumn::OBLIGATION_PERCENT:
			if (data.obligationPercent && *data.obligationPercent < 0.8)
			{
				return QColor(Qt::red);
			}
			break;
		case ObligationColumn::RESPONSED_RATIO:
			if (data.responsedRatio && *data.responsedRatio < 0.9)
			{
				return QColor(Qt::red);
			}
			break;
		case ObligationColumn::QUOTE_TIME_RATIO:
			if (data.quoteTimeRatio && *data.quoteTimeRatio < 0.8)
			{
				return QColor(Qt::red);
			}
			break;
		default:
			break;
		}
		return getTextColorByColumn(index.column());
	case Qt::BackgroundColorRole:
		return getBackgroundColorByColumn(index.column());
	case Qt::FontRole:
		switch (static_cast<ObligationColumn>(index.column()))
		{
		case ObligationColumn::OBLIGATION_PERCENT:
			if (data.obligationPercent && *data.obligationPercent < 0.8)
			{
				QFont boldFont = QFont();
				boldFont.setBold(true);
				return boldFont;
			}
			break;
		case ObligationColumn::RESPONSED_RATIO:
			if (data.responsedRatio && *data.responsedRatio < 0.9)
			{
				QFont boldFont = QFont();
				boldFont.setBold(true);
				return boldFont;
			}
			break;
		case ObligationColumn::QUOTE_TIME_RATIO:
			if (data.quoteTimeRatio && *data.quoteTimeRatio < 0.8)
			{
				QFont boldFont = QFont();
				boldFont.setBold(true);
				return boldFont;
			}
			break;
		default:
			break;
		}
		return QFont();
	default:
		break;
	}
	return QVariant();
}

void ObligationStaterModel::setFutureMode(bool flag_)
{
	if (_futureMode != flag_)
	{
		_futureMode = flag_;
		rebuildStatTree();
	}
}

void ObligationStaterModel::rebuildStatTree()
{
	beginResetModel();
	_data->deleteAllChilds();
	_isDataInitialized = false; 

	auto root = _data;

	auto& insModel = InstrumentDataModel::getInstance();
	 
	if (!_futureMode)
	{
		auto exchanges = insModel.getExchanges();
		for (auto& exchange : exchanges)
		{
			ObligationData exchangeData;
			exchangeData.exchangeId = exchange;
			exchangeData.type = ObligationData::Type::EXCHANGE;
			auto exchangeNode = new TreeItem<ObligationData>(exchangeData, root);
			root->appendChild(exchangeNode);

			auto underlyings = insModel.getUnderlyingsForExchange(exchange);
			for (auto& underlying : underlyings)
			{
				ObligationData underlyingData;
				underlyingData.exchangeId = exchange;
				underlyingData.underlyingId = underlying;
				underlyingData.type = ObligationData::Type::UNDERLYING;
				auto underlyingNode = new TreeItem<ObligationData>(underlyingData, exchangeNode);
				exchangeNode->appendChild(underlyingNode);


				auto expiries = insModel.getExpiryDateForUnderlying(exchange, underlying);
				QVector<QDate> continues = InstrumentDataModel::getInstance().getContinuousExpiryDateForUnderlying(exchange, underlying);
				QVector<QDate> responds;
				for (auto& expiry : expiries)
				{
					if (!continues.contains(expiry))
					{
						responds.push_back(expiry);
						continue;
					}
					ObligationData statData;
					statData.exchangeId = exchange;
					statData.underlyingId = underlying;
					statData.expiryDate = expiry;
					statData.type = ObligationData::Type::EXPIRY;
					auto expiryNode = new TreeItem<ObligationData>(statData, underlyingNode);
					underlyingNode->appendChild(expiryNode);
				}

				if (responds.isEmpty())
				{
					continue;
				} 
				ObligationData _respondingsData;
				_respondingsData.type = ObligationData::Type::RESPONDINGS;
				TreeItem<ObligationData>* _respondings = new TreeItem<ObligationData>(_respondingsData, underlyingNode);
				underlyingNode->appendChild(_respondings);

				for (auto& expiry : responds)
				{ 
					ObligationData statData;
					statData.exchangeId = exchange;
					statData.underlyingId = underlying;
					statData.expiryDate = expiry;
					statData.type = ObligationData::Type::EXPIRY;
					auto expiryNode = new TreeItem<ObligationData>(statData, _respondings);
					_respondings->appendChild(expiryNode);
				}
			}
		}  

	}
	else
	{
		auto exchanges = insModel.getFutureExchanges();
		for (auto& exchange : exchanges)
		{
			ObligationData exchangeData;
			exchangeData.exchangeId = exchange;
			exchangeData.type = ObligationData::Type::EXCHANGE;
			auto exchangeNode = new TreeItem<ObligationData>(exchangeData, root);
			root->appendChild(exchangeNode);

			auto underlyings = insModel.getFutureUnderlyingsForExchange(exchange);
			for (auto& underlying : underlyings)
			{
				ObligationData underlyingData;
				underlyingData.exchangeId = exchange;
				underlyingData.underlyingId = underlying;
				underlyingData.type = ObligationData::Type::UNDERLYING;
				auto underlyingNode = new TreeItem<ObligationData>(underlyingData, exchangeNode);
				exchangeNode->appendChild(underlyingNode);

				auto expiries = insModel.getFutureExpiryDateForUnderlying(exchange, underlying);
				QVector<QDate> continues = InstrumentDataModel::getInstance().getContinuousExpiryDateForUnderlying(exchange, underlying);
				QVector<QDate> responds; 
				for (auto& expiry : expiries)
				{
					if (!continues.contains(expiry))
					{
						responds.push_back(expiry);
						continue;
					}
					ObligationData statData;
					statData.exchangeId = exchange;
					statData.underlyingId = underlying;
					statData.expiryDate = expiry;
					statData.type = ObligationData::Type::EXPIRY;
					auto expiryNode = new TreeItem<ObligationData>(statData, underlyingNode);
					underlyingNode->appendChild(expiryNode);
				}

				if (responds.isEmpty())
				{
					continue;
				}
				ObligationData _respondingsData;
				_respondingsData.type = ObligationData::Type::RESPONDINGS;
				TreeItem<ObligationData>* _respondings = new TreeItem<ObligationData>(_respondingsData, underlyingNode);
				underlyingNode->appendChild(_respondings);

				for (auto& expiry : responds)
				{
					ObligationData statData;
					statData.exchangeId = exchange;
					statData.underlyingId = underlying;
					statData.expiryDate = expiry;
					statData.type = ObligationData::Type::EXPIRY;
					auto expiryNode = new TreeItem<ObligationData>(statData, _respondings);
					_respondings->appendChild(expiryNode);
				}
			}
		}
		 
	}

	std::function<void(TreeItem<ObligationData>*)> sortChild;
	sortChild = [&sortChild](TreeItem<ObligationData> *node)
	{
		node->childSort();
		for (auto child : node->_childItems)
		{
			sortChild(child);
		}
	};
	sortChild(_data); 
	endResetModel();
}

bool ObligationStaterModel::initializeData()
{
	beginResetModel();
	rebuildStatTree();
	recalc();
	endResetModel();
	return true;
}

void ObligationStaterModel::recalc()
{
	auto& abnormalModel = AbnormalNoticeDataModel::getInstance();
	auto root = _data;  

	for(auto exchangeNode : root->_childItems)
	{
		auto oldExchangeData = exchangeNode->data();
		auto exchange = oldExchangeData.exchangeId;

		ObligationData exchangeData;
		exchangeData.type = ObligationData::Type::EXCHANGE;
		exchangeData.exchangeId = exchange;

		for(auto underlyingNode : exchangeNode->_childItems)
		{
			auto oldUnderlyingData = underlyingNode->data();
			auto underlying = oldUnderlyingData.underlyingId;

			ObligationData underlyingData;
			underlyingData.type = ObligationData::Type::UNDERLYING;
			underlyingData.exchangeId = exchange;
			underlyingData.underlyingId = underlying;

			for(auto expiryNode : underlyingNode->_childItems)
			{
				if (expiryNode->data().type == ObligationData::Type::RESPONDINGS)
				{
					//  响应询价节点[7/2/2020 liujl5]
					auto _respondings = expiryNode;
					auto oldRespondingData = _respondings->data();
					ObligationData respondingData;
					respondingData.type = ObligationData::Type::RESPONDINGS;
					for (auto expiryNode : _respondings->_childItems)
					{
						auto oldExpiryData = expiryNode->data();
						auto expiry = oldExpiryData.expiryDate;

						auto& statData = getStatData(exchange, underlying, expiry);

						statData.calcRatios();
						statData.calcSpeeds(oldExpiryData);
						expiryNode->setData(statData);

						respondingData.add(statData);

						abnormalModel.setObligationPercents(exchange, underlying, expiry, statData.obligationPercent); 
					}
					respondingData.calcRatios();
					respondingData.calcSpeeds(oldRespondingData);
					_respondings->setData(respondingData);
					underlyingData.add(respondingData);
				}
				else {
					auto oldExpiryData = expiryNode->data();
					auto expiry = oldExpiryData.expiryDate;

					auto& statData = getStatData(exchange, underlying, expiry);

					statData.calcRatios();
					statData.calcSpeeds(oldExpiryData);
					expiryNode->setData(statData);

					underlyingData.add(statData);

					abnormalModel.setObligationPercents(exchange, underlying, expiry, statData.obligationPercent);

				}
			}
			underlyingData.calcRatios();
			underlyingData.calcSpeeds(oldUnderlyingData);
			underlyingNode->setData(underlyingData);

			exchangeData.add(underlyingData);

			abnormalModel.setSentOrderNum(exchange, underlying, underlyingData.totalOrderSentCount);
		}
		exchangeData.calcRatios();
		exchangeData.calcSpeeds(oldExchangeData);
		exchangeNode->setData(exchangeData);
	}

	emit dataChanged(QModelIndex(), QModelIndex(), { Qt::DisplayRole });
}

ObligationData ObligationStaterModel::getStatData(ExchangeId exchange, QString underlying, QDate expiry)
{
	auto& insModel = InstrumentDataModel::getInstance();
	auto& quoteRequestModel = QuoteRequestDataModel::getInstance();

	if (!_futureMode)
	{
		auto instruments = insModel.getInstrumentForExpiry(exchange, underlying, expiry);
		if (!instruments.size())
		{
			return ObligationData();
		}

		ObligationData statData;
		statData.type = ObligationData::Type::EXPIRY;
		statData.exchangeId = exchange;
		statData.underlyingId = underlying;
		statData.expiryDate = expiry;

		for (auto pPair : instruments)
		{
			QList<shared_ptr<InstrumentData>> pInstrumentSet{ pPair.first, pPair.second };

			for (auto pIns : pInstrumentSet)
			{
				if (pIns)
				{
					statData.selfOrderSentVolume += pIns->selfOrderSentVolume;
					statData.rightPosition += pIns->longPosition;
					statData.obligationPosition += pIns->shortPosition;
					if (pIns->kind == CallPut::CALL)
					{
						statData.longPosition += pIns->longPosition;
						statData.shortPosition += pIns->shortPosition;
					}
					else if (pIns->kind == CallPut::PUT)
					{
						statData.longPosition += pIns->shortPosition;
						statData.shortPosition += pIns->longPosition;
					}
					statData.marketVolume += pIns->marketVolume;
					statData.totalOrderCanceledCount += pIns->totalCancelCount;
					statData.totalOrderSentCount += pIns->totalSendCount;
					auto quoteRequestStat = quoteRequestModel.getQuoteResponseStatData(pIns->instrumentId);
					statData.responsedQuoteRequest += quoteRequestStat.responsedQuoteRequestNum;
					statData.totalQuoteRequest += quoteRequestStat.totalQuoteRequestNum;

					if (!pIns->isResponding && pIns->obligationCheckCount)
					{
						++statData.quoteTimeRatioCount;
						statData.quoteTimeRatioSum += (double)pIns->obligationFullfilCount / pIns->obligationCheckCount;
					}

					if (pIns->isContinuousBidding)
					{
						++statData.numOfObligatedContracts;
						if (!pIns->isResponding)
						{
							++statData.numOfQuotingContracts;
							auto bestPriceData = OptionPricingUtilities::bestPriceChecker(pIns);
							statData.numOfObligatedSides += bestPriceData.second;
							if (OptionPricingUtilities::obligationChecker(pIns))
							{
								++statData.numOfSelfSpreadCalcContracts;
								statData.selfSpreadRatioSum += OptionPricingUtilities::spreadRatio(pIns, true);
								statData.numOfBestPriceSides += bestPriceData.first;
							}
							if (pIns->marketBidVolume && pIns->marketAskVolume)
							{
								++statData.numOfMarketSpreadCalcContracts;
								statData.marketSpreadRatioSum += OptionPricingUtilities::spreadRatio(pIns, false);
							}
						}
					}
				}
			}
		}
		//statData.marketVolume /= 2;
		statData.selfTradedVolumeToday = TradeDataModel::getInstance().getTotalTradeVolumeToday(exchange, underlying, expiry);
		statData.freshTime = QDateTime::currentDateTime();

		return statData;
	}
	else //futureMode
	{
		auto pIns = insModel.getFutureInstrumentForExpiry(exchange, underlying, expiry);
		if (!pIns)
		{
			return ObligationData();
		}

		ObligationData statData;
		statData.type = ObligationData::Type::EXPIRY;
		statData.exchangeId = exchange;
		statData.underlyingId = underlying;
		statData.expiryDate = expiry;

		++statData.quoteTimeRatioCount;
		// 期货的连续义务分母采用全天长度, 用以衡量义务完成进度
		// 服务端精确计算符合义务时间，单位ms
		statData.quoteTimeRatioSum = (double)pIns->obligationFullfilCount * 0.001;
		// 白盘225min
		if (underlying == "au" || underlying == "ag")
		{
			// 夜盘330min
			statData.quoteTimeRatioSum /= 555 * 60;
		}
		else if (underlying == "sn")
		{
			// 夜盘240min
			statData.quoteTimeRatioSum /= 465 * 60;
		}
		else
		{
			// 夜盘120min
			statData.quoteTimeRatioSum /= 345 * 60;
		}

		return statData;
	}
}

ObligationData ObligationStaterModel::getUnderlyingStatData(ExchangeId exchange_, QString underlying_)
{
	auto root = _data;
	for (auto exchangeNode : root->_childItems)
	{
		auto exchange = exchangeNode->data().exchangeId;
		for (auto underlyingNode : exchangeNode->_childItems)
		{
			auto underlying = underlyingNode->data().underlyingId;
			if (exchange == exchange_ && underlying == underlying_)
			{
				return underlyingNode->data();
			}
		}
	}
	return ObligationData();
}

QString ObligationStaterModel::getLog()
{
	QString log = "";
	auto title = LOG_DATA_DELIMINATOR
		+ getFixLengthString("ID", 15, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
		+ getFixLengthString("瞬时连续义务", 24, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
		+ getFixLengthString("我方最好价占比", 24, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
		+ getFixLengthString("我方价差", 8, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
		+ getFixLengthString("市场价差", 8, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
		+ getFixLengthString("回应比例", 24, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
		+ getFixLengthString("成交占比", 24, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
		+ getFixLengthString("成交委托比", 24, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
		+ getFixLengthString("连续义务时间", 12, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
		+ getFixLengthString("撤单数", 8, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
		+ getFixLengthString("报单数", 8, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
		+ getFixLengthString("委托数", 8, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
		+ getFixLengthString("权利/义务仓", 24, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
		+ getFixLengthString("多/空仓", 24, Qt::AlignCenter) + LOG_DATA_DELIMINATOR;
	auto delimeter = getRepeatString('-', title.toLocal8Bit().length());

	log += getFixLengthString("义务统计", title.toLocal8Bit().length(), Qt::AlignCenter) + "\n";
	log += delimeter + "\n" + title + "\n" + delimeter + "\n";

	auto root = _data; 
	for (auto exchangeNode : root->_childItems)
	{
		auto exchange = exchangeNode->data().exchangeId;
		log += LOG_DATA_DELIMINATOR + getFixLengthString(ExchangeIdText[exchange], 15, Qt::AlignLeft) + exchangeNode->data().getLog() + "\n";

		for (auto underlyingNode : exchangeNode->_childItems)
		{
			auto underlying = underlyingNode->data().underlyingId;
			log += LOG_DATA_DELIMINATOR + getFixLengthString(underlying, 15, Qt::AlignCenter) + underlyingNode->data().getLog() + "\n";

			for (auto expiryNode : underlyingNode->_childItems)
			{
				if (expiryNode->data().type == ObligationData::Type::RESPONDINGS)
				{
					//  响应询价节点[7/2/2020 liujl5]
					for (auto expiryNode : underlyingNode->_childItems) {
						auto expiry = expiryNode->data().expiryDate;
						log += LOG_DATA_DELIMINATOR + getFixLengthString(expiry.toString("yyyy-MM-dd"), 15, Qt::AlignRight) + expiryNode->data().getLog() + "\n"; 
					}
				}
				else {
					auto expiry = expiryNode->data().expiryDate;
					log += LOG_DATA_DELIMINATOR + getFixLengthString(expiry.toString("yyyy-MM-dd"), 15, Qt::AlignRight) + expiryNode->data().getLog() + "\n";
 				}			
			}
		}
	}
	log += delimeter + "\n";

	return log;
}
