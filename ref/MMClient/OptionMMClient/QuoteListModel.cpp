#include "QuoteListModel.h"
#include "InstrumentDataModel.h"
#include "MessageService.h"
#include "Functions.h"
#include "PortfolioDataModel.h" 

#include <QMessageBox>
#include <QCoreApplication>
#include <QAbstractButton>

using namespace std;
using namespace cms;

const QMap<QuoteColumnHeader, QString> QuoteListModel::headerText
{
        { QuoteColumnHeader::QUOTE_ID, "Quote ID" },
		{ QuoteColumnHeader::INSTRUMENT_ID, "Instrument ID" },
		{ QuoteColumnHeader::INTERNAL_QUOTE_ID, "Internal ID" },
		{ QuoteColumnHeader::QUOTE_STATUS, "Quote Status" },
        { QuoteColumnHeader::ASK_INTERNAL_ORDER_ID, "Ask IID" },
        { QuoteColumnHeader::ASK_OPEN_CLOSE, "Ask O/C" },
        { QuoteColumnHeader::ASK_PRICE, "Ask Price" },
        { QuoteColumnHeader::ASK_TOTAL_VOLUME, "Ask Rsd.Vol." },
        { QuoteColumnHeader::ASK_TRADED_VOLUME, "Ask Trd.Vol." },
        { QuoteColumnHeader::ASK_VOLUME_ORIGINAL_TOTAL, "Ask Org.Vol." },
        { QuoteColumnHeader::ASK_STATUS, "Ask Status" },
        { QuoteColumnHeader::BID_INTERNAL_ORDER_ID, "Bid IID" },
		{ QuoteColumnHeader::BID_OPEN_CLOSE, "Bid O/C" },
		{ QuoteColumnHeader::BID_PRICE, "Bid Price" },
		{ QuoteColumnHeader::BID_TOTAL_VOLUME, "Bid Rsd.Vol." },
		{ QuoteColumnHeader::BID_TRADED_VOLUME, "Bid Trd.Vol." },
		{ QuoteColumnHeader::BID_VOLUME_ORIGINAL_TOTAL, "Bid Org.Vol." },
		{ QuoteColumnHeader::BID_STATUS, "Bid Status" },	
        { QuoteColumnHeader::ERROR_MESSAGE, "Err.Msg." },
        { QuoteColumnHeader::STRATEGY_ID, "Strategy" },
        { QuoteColumnHeader::PORTFOLIO_ID, "Portfolio" },
        { QuoteColumnHeader::EXCHANGE_ID, "Exchange" },
        { QuoteColumnHeader::PLATFORM_ID, "Platform" },
        { QuoteColumnHeader::SOURCE_ID, "Source" },
        { QuoteColumnHeader::LEVEL, "Level" },
        { QuoteColumnHeader::TRADE_TIME, "Trade Time" }, 
 //       { QuoteColumnHeader::COMMENTS, "Comments" },
};

QString QuoteData::getLog()
{
        auto instrumentData = InstrumentDataModel::getInstance().getInstrumentById(instrumentId);
        QString log = LOG_DATA_DELIMINATOR;
// 
//         log += getFixLengthString(QString::number(askInternalOrderId), 20, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
//         log += getFixLengthString(quoteId, 20, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
//         log += getFixLengthString(instrumentId, 15, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
//         log += getFixLengthString(LongShortText[longShort], 13, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
//         log += getFixLengthString(OpenCloseText[askOpenClose], 13, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
//         log += getFixLengthString(OrderTypeText[orderType], 13, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
//         log += getFixLengthString(MatchConditionText[matchCondition], 13, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
//         auto price = instrumentData ? (double)askOrderPrice / instrumentData->minTickMultiplier : 0.0;
//         log += getFixLengthString(QString::number(price, 'f', 2), 10, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
//         log += getFixLengthString(QString::number(askVolumeOriginalTotal), 6, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
//         log += getFixLengthString(QString::number(askVolumeTraded), 6, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
//         log += getFixLengthString(QString::number(askVolumeTotal), 6, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
//         log += getFixLengthString(OrderStatusText[askOrderStatus], 6, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
//         log += getFixLengthString(errorMessage, 50, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
//         log += getFixLengthString(QString::number(strategyId), 12, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
//         log += getFixLengthString(level < 0 ? "" : QString::number(level), 5, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
//         log += getFixLengthString(PortfolioDataModel::getInstance().getPortfolioById(portfolioId)->portfolioName, 10, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
//         log += getFixLengthString(ExchangeIdText[exchangeId], 22, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
//         log += getFixLengthString(PlatformIdText[platformId], 13, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
//         log += getFixLengthString(SourceIdText[sourceId], 13, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
//         log += getFixLengthString(lastTradedTime.toString("yyyy-MM-dd hh:mm:ss"), 20, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
//         log += getFixLengthString(lastUpdateTime.toString("yyyy-MM-dd hh:mm:ss"), 20, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
//         log += getFixLengthString(comments, 15, Qt::AlignRight) + LOG_DATA_DELIMINATOR;

        return log;
}

QuoteListModel::QuoteListModel(QObject *parent)
        : QAbstractTableModel(parent)
{
        connect(this, &QuoteListModel::dataUpdated, this, &QuoteListModel::onDataUpdate, Qt::QueuedConnection);
        setupMQSession();
}

int QuoteListModel::rowCount(const QModelIndex &parent) const
{
        return _data.size();
}

int QuoteListModel::columnCount(const QModelIndex &parent) const
{
        return static_cast<int>(QuoteColumnHeader::Count);
}

QVariant QuoteListModel::data(const QModelIndex &index, int role) const
{
        if (role == Qt::DisplayRole)
        {
                auto column = static_cast<QuoteColumnHeader>(index.column());
                auto rowData = _data[index.row()];
                auto instrumentData = InstrumentDataModel::getInstance().getInstrumentById(rowData->instrumentId);
                switch (column)
				{
				case QuoteColumnHeader::QUOTE_ID:
					return rowData->quoteId;
				case QuoteColumnHeader::INSTRUMENT_ID:
					return rowData->instrumentId;
				case QuoteColumnHeader::INTERNAL_QUOTE_ID:
					return rowData->internalQuoteId;
                case QuoteColumnHeader::ASK_INTERNAL_ORDER_ID:
					return rowData->askInternalOrderId;
				case QuoteColumnHeader::ASK_OPEN_CLOSE:
					return OpenCloseText[rowData->askOpenClose];
				case QuoteColumnHeader::ASK_PRICE:
					return QString::number((double)rowData->askOrderPrice / instrumentData->minTickMultiplier, 'f', instrumentData->numOfDigits);
				case QuoteColumnHeader::ASK_TOTAL_VOLUME:
					return rowData->askVolumeTotal;
				case QuoteColumnHeader::ASK_TRADED_VOLUME:
					return rowData->askVolumeTraded;
				case QuoteColumnHeader::ASK_STATUS:
					return OrderStatusText[rowData->askOrderStatus];
				case QuoteColumnHeader::ASK_VOLUME_ORIGINAL_TOTAL:
					return rowData->askVolumeOriginalTotal;
                case QuoteColumnHeader::BID_INTERNAL_ORDER_ID:
                        return rowData->bidInternalOrderId;
                case QuoteColumnHeader::BID_OPEN_CLOSE:
                        return OpenCloseText[rowData->bidOpenClose];
				case QuoteColumnHeader::BID_PRICE:
					return QString::number((double)rowData->bidOrderPrice / instrumentData->minTickMultiplier, 'f', instrumentData->numOfDigits);
				case QuoteColumnHeader::BID_TOTAL_VOLUME:
					return rowData->bidVolumeTotal;
				case QuoteColumnHeader::BID_TRADED_VOLUME:
					return rowData->bidVolumeTraded;
				case QuoteColumnHeader::BID_STATUS:
					return OrderStatusText[rowData->bidOrderStatus];
				case QuoteColumnHeader::BID_VOLUME_ORIGINAL_TOTAL:
					return rowData->bidVolumeOriginalTotal;
				case QuoteColumnHeader::QUOTE_STATUS:
					return OrderStatusText[rowData->quoteStatus];
                case QuoteColumnHeader::ERROR_MESSAGE:
                        return rowData->errorMessage;
                case QuoteColumnHeader::STRATEGY_ID:
                        return rowData->strategyId < 0 ? "Manual" : QString::number(rowData->strategyId);
                case QuoteColumnHeader::PORTFOLIO_ID:
                        return rowData->portfolioId;
                case QuoteColumnHeader::PLATFORM_ID:
                        return PlatformIdText[rowData->platformId];
                case QuoteColumnHeader::SOURCE_ID:
                        return SourceIdText[rowData->sourceId];
                case QuoteColumnHeader::EXCHANGE_ID:
                        return ExchangeIdText[rowData->exchangeId];
                case QuoteColumnHeader::TRADE_TIME:
                        return rowData->lastTradedTime.toString("yyyy-MM-dd hh:mm:ss"); 
                case QuoteColumnHeader::LEVEL:
                        return rowData->level < 0 ? "" : QString::number(rowData->level);
//                 case QuoteColumnHeader::COMMENTS:
//                         return rowData->comments;
                default:
                        break;
                }
        }
        else if (role == Qt::UserRole)
        {
                std::shared_ptr<QuoteData> rowData = _data[index.row()];
                return QVariant::fromValue(rowData);
        }
        return QVariant();
}

QVariant QuoteListModel::headerData(int section, Qt::Orientation orientation, int role) const
{
        if (orientation == Qt::Horizontal)
        {
                if (role == Qt::DisplayRole)
                        return headerText[static_cast<QuoteColumnHeader>(section)];
        }
        return QVariant();
}

Qt::ItemFlags QuoteListModel::flags(const QModelIndex &index) const
{
        return QAbstractTableModel::flags(index);
}

void QuoteListModel::setupMQSession()
{
        auto settings = new QSettings(CONFIG_FILE_PATH, QSettings::IniFormat);
        _session = MessageService::getInstance().createSession(Session::AUTO_ACKNOWLEDGE);
        _destinationC2S.reset(_session->createQueue(settings->value("MessageService/client_side_demand").toString().toStdString()));
        _destinationS2C.reset(_session->createTopic(settings->value("MessageService/server_side_publish").toString().toStdString()));
        _consumer.reset(_session->createConsumer(_destinationS2C.get(), QString("Group=%1").arg((int)MessageGroup::QUOTE).toStdString()));
        _consumer->setMessageListener(this);
        //_consumer.reset(_session->createConsumer(_destinationS2C.get()));
        _producer.reset(_session->createProducer(_destinationC2S.get()));
        _producer->setDeliveryMode(DeliveryMode::NON_PERSISTENT);
}

bool QuoteListModel::initializeData()
{
        using namespace std;
        beginResetModel();
        _data.clear();
        _dataMap.clear();

        unique_ptr<Session> session(MessageService::getInstance().createSession());
        unique_ptr<TemporaryQueue> tmpQueue(session->createTemporaryQueue());
        unique_ptr<MessageConsumer> tmpConsumer(session->createConsumer(tmpQueue.get()));

        unique_ptr<MapMessage> queryAllOrderMessage(session->createMapMessage());
        queryAllOrderMessage->setByteProperty("Group", static_cast<int>(MessageGroup::QUOTE));
        queryAllOrderMessage->setByteProperty("Type", QUERY_ALL_MANUAL_QUOTES);
        queryAllOrderMessage->setCMSReplyTo(tmpQueue.get());
        _producer->send(queryAllOrderMessage.get());
        bool isLast = false;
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
                                onDataUpdate(parseMessage(message.get()));
                        }
                        QCoreApplication::processEvents();
                }
        }
        catch (cms::IllegalStateException const& e)
        {
                //QMessageBox::warning(0, "IllegalStateException", e.what(), QMessageBox::Ok);
                return false;
        } 

        if (isLast)
        {
                endResetModel();

                _isDataInitialized = true;
                return true;
        }
        else
        {
                endResetModel();
                return false;
        }
}

void QuoteListModel::onDataUpdate(std::shared_ptr<QuoteData> newData_)
{
        if (_dataMap.contains(newData_->askInternalOrderId))
        {
                auto &pair = _dataMap[newData_->askInternalOrderId];
                pair.second = newData_;
                _data[pair.first] = newData_;
                auto row = pair.first;
                dataChanged(index(row, 0), index(row, columnCount() - 1));
        }
        else
        {
                beginInsertRows(QModelIndex(), _data.size(), _data.size());
                _data.push_back(newData_);
                auto index = _data.size() - 1;
                _dataMap[newData_->askInternalOrderId] = QPair<int, std::shared_ptr<QuoteData>>(index, newData_);
                endInsertRows();
        }

        if (isUnfinishedStatus(newData_->askOrderStatus))
        {
                if (!_unfinishedOrderSet.contains(newData_->askInternalOrderId))
                {
                        _unfinishedOrderSet.insert(newData_->askInternalOrderId);
                }
        }
        else
        {
                if (_unfinishedOrderSet.contains(newData_->askInternalOrderId))
                {
                        _unfinishedOrderSet.remove(newData_->askInternalOrderId);
                }
        }
}

std::shared_ptr<QuoteData> QuoteListModel::parseMessage(cms::MapMessage const* message_)
{
        using namespace std;
        shared_ptr<QuoteData> rowData = make_shared<QuoteData>();

		rowData->quoteId = QString::fromStdString(message_->getString("quoteId"));
		rowData->instrumentId = QString::fromStdString(message_->getString("instrumentId"));
		rowData->internalQuoteId = message_->getInt("internalQuoteId");
		rowData->quoteStatus = static_cast<OrderStatus>(message_->getByte("quoteStatus"));
		rowData->askInternalOrderId = message_->getInt("askInternalOrderId");
		rowData->askOpenClose = static_cast<OpenClose>(message_->getByte("askOpenClose"));
		rowData->askOrderPrice = message_->getInt("askOrderPrice");
		rowData->askVolumeOriginalTotal = message_->getInt("askVolumeOriginalTotal");
		rowData->askVolumeTotal = message_->getInt("askVolumeTotal");
		rowData->askVolumeTraded = message_->getInt("askVolumeTraded");
		rowData->askOrderStatus = static_cast<OrderStatus>(message_->getByte("askOrderStatus"));

		rowData->bidInternalOrderId = message_->getInt("bidInternalOrderId");
		rowData->bidOpenClose = static_cast<OpenClose>(message_->getByte("bidOpenClose"));
		rowData->bidOrderPrice = message_->getInt("bidOrderPrice");
		rowData->bidVolumeOriginalTotal = message_->getInt("bidVolumeOriginalTotal"); 
		rowData->bidVolumeTotal = message_->getInt("bidVolumeTotal");
		rowData->bidVolumeTraded = message_->getInt("bidVolumeTraded");
		rowData->bidOrderStatus = static_cast<OrderStatus>(message_->getByte("bidOrderStatus"));
		 
        rowData->sourceId = static_cast<SourceId>(message_->getByte("sourceId"));
		rowData->platformId = static_cast<PlatformId>(message_->getByte("platformId"));
		rowData->portfolioId = message_->getInt("portfolioId");
		rowData->errorMessage = QString::fromStdString(message_->getString("errorMessage"));
		rowData->strategyId = message_->getInt("strategyId");
		rowData->level = message_->getInt("level");
		rowData->exchangeId = static_cast<ExchangeId>(message_->getByte("exchangeId"));

    //    message_->setInt("correlatedQuoteId", order_.correlatedQuoteId);
        rowData->lastTradedTime = intTimeToDateTime(message_->getLong("tradeTime"));

        //rowData->comments = QString::fromStdString(message_->getString("comments"));

        return rowData;
}

QDateTime QuoteListModel::intTimeToDateTime(long long time_)
{
        //time_:YYYYmmDDHHMMSS
        if (time_ < 0)
        {
                return QDateTime();
        }
        int ymd = time_ / 1000000;
        int hms = time_ % 1000000;
        return QDateTime(QDate(ymd / 10000, ymd / 100 % 100, ymd % 100), QTime(hms / 10000, hms / 100 % 100, hms % 100));
}

void QuoteListModel::onMessage(cms::Message const* message_)
{
        using namespace std;
        MapMessage const* mapMessage = dynamic_cast<MapMessage const*>(message_);
        MessageType type = (MessageType)mapMessage->getByteProperty("Type");
        RespondResult result;
        switch (type)
        {
        case PUBLISH_MANUAL_QUOTE:
                emit dataUpdated(parseMessage(dynamic_cast<MapMessage const*>(mapMessage->clone())));
                break; 
        default:
                break;
        }
}

void QuoteListModel::sendQuote(QuoteData const& order_)
{
        unique_ptr<MapMessage> message(_session->createMapMessage());
        message->setByteProperty("Group", (int)MessageGroup::QUOTE);
        message->setByteProperty("Type", MANUAL_SEND_QUOTE);
        message->setString("instrumentId", order_.instrumentId.toStdString());
        message->setByte("exchangeId", static_cast<unsigned char>(order_.exchangeId));
        message->setInt("askOrderPrice", order_.askOrderPrice);
        message->setInt("askVolumeOriginalTotal", order_.askVolumeOriginalTotal);
		message->setByte("askOpenClose", static_cast<unsigned char>(order_.askOpenClose));

		message->setInt("bidOrderPrice", order_.bidOrderPrice);
		message->setInt("bidVolumeOriginalTotal", order_.bidVolumeOriginalTotal);
		message->setByte("bidOpenClose", static_cast<unsigned char>(order_.bidOpenClose));

        message->setInt("portfolioId", order_.portfolioId);
        _producer->send(message.get());
}

void QuoteListModel::deleteQuote(QuoteData const& order_)
{
        unique_ptr<MapMessage> message(_session->createMapMessage());
        message->setByteProperty("Group", (int)MessageGroup::QUOTE);
        message->setByteProperty("Type", MANUAL_DELETE_QUOTE);
        message->setString("instrumentId", order_.instrumentId.toStdString());
        message->setString("quoteId", order_.quoteId.toStdString());
        message->setInt("internalQuoteId", order_.internalQuoteId);
        _producer->send(message.get());
}

QVector<std::shared_ptr<QuoteData>> QuoteListModel::getUnfinishedOrders(QString instrumentId_)
{
        QVector<std::shared_ptr<QuoteData>> ret;
        for (auto unfinishedId : _unfinishedOrderSet)
        {
                auto pOrder = _dataMap[unfinishedId].second;
                if (pOrder->instrumentId == instrumentId_)
                {
                        ret.push_back(pOrder);
                }
        }
        return ret;
}

void QuoteListModel::deleteQuoteByInstrument(QString instrumentId_/*, LongShort longShort_*/)
{
        for (auto unfinishedId : _unfinishedOrderSet)
        {
                auto pOrder = _dataMap[unfinishedId].second;
                if (pOrder->instrumentId == instrumentId_ /*&& pOrder->longShort == longShort_*/)
                {
                        deleteQuote(*pOrder);
                }
        }
}
 

void QuoteListModel::deleteAllQuotes()
{
        auto finishSet = _unfinishedOrderSet;
        for (auto unfinishedId : finishSet)
        {
                auto pOrder = _dataMap[unfinishedId].second;
                deleteQuote(*pOrder);
        }
}

QString QuoteListModel::getLog()
{
        QString log = "";
// 
//         auto title = LOG_DATA_DELIMINATOR
//                 + getFixLengthString("InternalOrderId", 20, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
//                 + getFixLengthString("OrderId", 20, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
//                 + getFixLengthString("InstrumentId", 15, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
//                 + getFixLengthString("LongShort", 13, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
//                 + getFixLengthString("OpenClose", 13, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
//                 + getFixLengthString("OrderType", 13, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
//                 + getFixLengthString("MatchCond.", 13, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
//                 + getFixLengthString("Price", 10, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
//                 + getFixLengthString("VolOrg", 6, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
//                 + getFixLengthString("VolTrd", 6, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
//                 + getFixLengthString("VolTtl", 6, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
//                 + getFixLengthString("Status", 6, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
//                 + getFixLengthString("Error Message", 50, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
//                 + getFixLengthString("StrategyId", 12, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
//                 + getFixLengthString("Level", 5, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
//                 + getFixLengthString("Portfolio", 10, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
//                 + getFixLengthString("ExchangeId", 22, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
//                 + getFixLengthString("PlatformId", 13, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
//                 + getFixLengthString("SourceId", 13, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
//                 + getFixLengthString("LastTradedTime", 20, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
//                 + getFixLengthString("LastUpdateTime", 20, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
//                 + getFixLengthString("Comments", 15, Qt::AlignCenter) + LOG_DATA_DELIMINATOR;
//         auto delimeter = getRepeatString('-', title.toLocal8Bit().length());
// 
//         log += getFixLengthString("下单记录", title.toLocal8Bit().length(), Qt::AlignCenter) + "\n";
//         log += delimeter + "\n" + title + "\n" + delimeter + "\n";
// 
//         for (auto order : _data)
//         {
//                 log += order->getLog() + "\n";
//         }
//         log += delimeter + "\n";

        return log;
}
 
