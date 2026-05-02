#include "StrategyDataModel.h"
#include "MessageService.h"
#include "PortfolioDataModel.h"
#include "Functions.h"
#include "EditStrategyParameterDialog.h"
#include "StrategyActiveActionDialog.h"
#include "StrategyForm.h"

#include <QMessageBox>
#include <QEventLoop>
#include <QSettings>
#include <QAbstractButton>
#include <QCoreApplication>

using namespace std;

const QMap<StrategyColumnHeader, QString> StrategyDataModel::headerText
{
	{ StrategyColumnHeader::STRATEGY_ID, "Strategy ID" },
	{ StrategyColumnHeader::STRATEGY_STATUS, "Status" },
	{ StrategyColumnHeader::PRICE_SUGGESTOR, "Price Suggestor" },
	{ StrategyColumnHeader::PORTFOLIO_ID, "Portfolio ID" },
	{ StrategyColumnHeader::STRATEGY_TYPE, "Strategy Type" },
	{ StrategyColumnHeader::APPLIED_INSTRUMENTS, "Applied Instruments" },
	{ StrategyColumnHeader::PARAMETERS, "Parameters" },
	{ StrategyColumnHeader::IS_ALIVE, "Is Alive" },
	{ StrategyColumnHeader::IS_QUOTING_STRATEGY, "Is Quoting" },
	{ StrategyColumnHeader::USE_QUOTE, "Use double Quoter" },
	{ StrategyColumnHeader::IS_QUOTE_DELETE_REQUIRED, "Delete Quote" },
	{ StrategyColumnHeader::LEVEL, "Level" },
	{ StrategyColumnHeader::COMMENTS, "Comments" },
};

QString StrategyData::getLog()
{
	QString log = LOG_DATA_DELIMINATOR;

	log += getFixLengthString(QString::number(strategyId), 10, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
	log += getFixLengthString(PriceSuggestorText[priceSuggestor], 30, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
	log += getFixLengthString(PortfolioDataModel::getInstance().getPortfolioById(portfolioId)->portfolioName, 15, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
	log += getFixLengthString(StrategyTypeIdText[strategyTypeId], 35, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
	log += getFixLengthString(QString::number(isAlive), 8, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
	log += getFixLengthString(QString::number(isQuotingStrategy), 11, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
	log += getFixLengthString(QString::number(useQuote), 11, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
	log += getFixLengthString(QString::number(isQuoteDeleteRequired), 9, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
	log += getFixLengthString(QString::number(level), 8, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
	log += getFixLengthString(comments, 30, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
	log += getFixLengthString(parameters, 100, Qt::AlignRight) + LOG_DATA_DELIMINATOR;

	return log;
}

QList<QString> StrategyDataModel::getColumnHeaders()
{
	return headerText.values();
}

StrategyDataModel::StrategyDataModel(QObject *parent) : QAbstractTableModel(parent)
{
	setupMQSession();
	connect(this, &StrategyDataModel::dataReceived, this, &StrategyDataModel::onDataGet, Qt::QueuedConnection);
};

bool StrategyDataModel::initializeData()
{
	beginResetModel();
	_data.clear();
	_dataMap.clear();

	unique_ptr<Session> session(MessageService::getInstance().createSession());
	unique_ptr<MapMessage> message(session->createMapMessage());
	message->setByteProperty("Group", static_cast<int>(MessageGroup::STRATEGY));
	message->setByteProperty("Type", QUERY_ALL_STRATEGIES);
	unique_ptr<TemporaryQueue> tmpQueue(session->createTemporaryQueue());
	unique_ptr<MessageConsumer> tmpConsumer(session->createConsumer(tmpQueue.get()));
	message->setCMSReplyTo(tmpQueue.get());
	_producer->send(message.get());
	string messageId = message->getCMSMessageID();

	//QMessageBox messageBox;
	//messageBox.setText("Initializing strategies...");
	//messageBox.setWindowTitle("Initializing");
	//messageBox.setStandardButtons(QMessageBox::Cancel);
	//messageBox.show();
	//auto stopWaiting = [&tmpConsumer, &messageBox](QAbstractButton* button)
	//{
	//	if (messageBox.buttonRole(button) == QMessageBox::RejectRole)
	//		tmpConsumer->close();
	//};
	//connect(&messageBox, &QMessageBox::buttonClicked, stopWaiting);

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
				onDataGet(parseMessage(message.get()));
			}
			QCoreApplication::processEvents();
		}
	}
	catch (cms::IllegalStateException const& e)
	{
		return false;
	}

	if (isLast)
	{
		_isDataInitialized = true;
		qSort(_data.begin(), _data.end(), [](shared_ptr<StrategyData> left, shared_ptr<StrategyData> right) { return left->strategyId < right->strategyId; });
		endResetModel();

		//[4/20/2020 liujl5]
		//解决“偶发策略界面应用的合约有时应用过了之后不会自动立即刷新，要点击一下应用合约的格子才会刷新出来。
		//StrategyDataModel::onDataGet根据_data.size()顺序设置index与上方qSort存在冲突
		for (size_t i = 0; i < _data.size(); ++i)
		{
			_data.at(i)->index = i;
		}

		return true;
	}
	else
	{
		endResetModel();
		return false;
	}
}

int StrategyDataModel::rowCount(const QModelIndex &parent) const
{
	return _data.size();
}

int StrategyDataModel::columnCount(const QModelIndex &parent) const
{
	return static_cast<int>(StrategyColumnHeader::Count);
}

QVariant StrategyDataModel::data(const QModelIndex &index, int role) const
{
	if (role == Qt::DisplayRole || role == Qt::EditRole)
	{
		auto column = static_cast<StrategyColumnHeader>(index.column());
		auto rowData = _data[index.row()];
		switch (column)
		{
		case StrategyColumnHeader::STRATEGY_ID:
			return rowData->strategyId;
		case StrategyColumnHeader::STRATEGY_STATUS:
			return StrategyStatusText[rowData->status];
		case StrategyColumnHeader::PRICE_SUGGESTOR:
			return PriceSuggestorText[rowData->priceSuggestor];
		case StrategyColumnHeader::PORTFOLIO_ID:
			return PortfolioDataModel::getInstance().getPortfolioById(rowData->portfolioId)->portfolioName;
		case StrategyColumnHeader::STRATEGY_TYPE:
			return StrategyTypeIdText[rowData->strategyTypeId];
		case StrategyColumnHeader::APPLIED_INSTRUMENTS:
			return rowData->appliedInstruments;
		case StrategyColumnHeader::PARAMETERS:
			return rowData->parameters;
		case StrategyColumnHeader::IS_ALIVE:
			return rowData->isAlive; 
		case StrategyColumnHeader::IS_QUOTING_STRATEGY:
			return rowData->isQuotingStrategy;
		case StrategyColumnHeader::USE_QUOTE:
			return rowData->useQuote;
		case StrategyColumnHeader::IS_QUOTE_DELETE_REQUIRED:
			return rowData->isQuoteDeleteRequired;
		case StrategyColumnHeader::LEVEL:
			return rowData->level;
		case StrategyColumnHeader::COMMENTS:
			return rowData->comments;
		default:
			break;
		}
	}
	else if (role == Qt::BackgroundColorRole)
	{
		auto rowData = _data[index.row()];
		QColor startedColor = QColor(Qt::green);
		startedColor.setAlpha(64);
		QColor stoppedColor = QColor(Qt::red);
		stoppedColor.setAlpha(64);
		switch (rowData->status)
		{
		case StrategyStatus::STARTED:
			return startedColor;
		default:
			return stoppedColor;
		}
	}
	else if (role == Qt::UserRole)
	{
		auto rowData = _data[index.row()];
		return QVariant::fromValue(rowData);
	}
	return QVariant();
}

QVariant StrategyDataModel::headerData(int section, Qt::Orientation orientation, int role) const
{
	if (orientation == Qt::Horizontal)
	{
		if (role == Qt::DisplayRole)
			return headerText[static_cast<StrategyColumnHeader>(section)];
	}
	return QVariant();
}

bool StrategyDataModel::setParameter(const StrategyData& strategy_, const QString& paras_)
{
	unique_ptr<MapMessage> message(_session->createMapMessage());
	message->setByteProperty("Group", (int)MessageGroup::STRATEGY);
	message->setByteProperty("Type", UPDATE_STRATEGY);
	message->setInt("strategyId", strategy_.strategyId);
	message->setString("parameters", paras_.toStdString());
	_producer->send(message.get());
	return true;
}

bool StrategyDataModel::setData(const QModelIndex &index, const QVariant &value, int role)
{
	if (role == Qt::EditRole)
	{
		auto column = static_cast<StrategyColumnHeader>(index.column());
		auto &rowData = _data[index.row()];
		unique_ptr<MapMessage> message(_session->createMapMessage());
		message->setByteProperty("Group", (int)MessageGroup::STRATEGY);
		message->setByteProperty("Type", UPDATE_STRATEGY);
		message->setInt("strategyId", rowData->strategyId);
		switch (column)
		{
		case StrategyColumnHeader::STRATEGY_ID:
			if (value.toString() != QString(""))
			{
				rowData->strategyId = value.toInt();
				message->setInt("strategyId", rowData->strategyId);
			}
			break;
		case StrategyColumnHeader::PRICE_SUGGESTOR:
			if (value.toString() != QString(""))
			{
				rowData->priceSuggestor = static_cast<PriceSuggestor>(value.toInt());
				message->setByte("priceSuggestor", (unsigned char)rowData->priceSuggestor);
			}
			break;
		case StrategyColumnHeader::PORTFOLIO_ID:
			if (value.toString() != QString(""))
			{
				rowData->portfolioId = value.toInt();
				message->setInt("portfolioId", rowData->portfolioId);
			}
			break;
		case StrategyColumnHeader::PARAMETERS:
		{
			rowData->parameters = value.toString();
			message->setString("parameters", rowData->parameters.toStdString());
			break;
		}
		case StrategyColumnHeader::IS_ALIVE:
			if (value.toString() != QString(""))
			{
				rowData->isAlive = value.toBool();
				message->setBoolean("isAlive", rowData->isAlive);
			}
			break;
		case StrategyColumnHeader::IS_QUOTING_STRATEGY:
			if (value.toString() != QString(""))
			{
				rowData->isQuotingStrategy = value.toBool();
				message->setBoolean("isQuotingStrategy", rowData->isQuotingStrategy);
			}
			break;
		case StrategyColumnHeader::USE_QUOTE:
			if (value.toString() != QString(""))
			{
				rowData->useQuote = value.toBool();
				message->setBoolean("useQuote", rowData->useQuote);
			}
			break;
		case StrategyColumnHeader::IS_QUOTE_DELETE_REQUIRED:
			if (value.toString() != QString(""))
			{
				rowData->isQuoteDeleteRequired = value.toBool();
				message->setBoolean("isQuoteDeleteRequired", rowData->isQuoteDeleteRequired);
			}
			break;
		case StrategyColumnHeader::COMMENTS:
			rowData->comments = value.toString();
			message->setString("comments", rowData->comments.toStdString());
			break;
		case StrategyColumnHeader::LEVEL:
			if (value.toString() != QString(""))
			{
				rowData->level = value.toInt();
				message->setInt("level", rowData->level);
			}
			break;
		default:
			break;
		}
		_producer->send(message.get());
		emit dataChanged(index, index);
		return true;
	}
	return false;
}

Qt::ItemFlags StrategyDataModel::flags(const QModelIndex &index) const
{
	switch (static_cast<StrategyColumnHeader>(index.column()))
	{
	case StrategyColumnHeader::STRATEGY_ID:
	case StrategyColumnHeader::STRATEGY_TYPE:
	case StrategyColumnHeader::STRATEGY_STATUS:
		return QAbstractTableModel::flags(index);
	default:
		return QAbstractTableModel::flags(index) | Qt::ItemIsEditable;
	}
}

void StrategyDataModel::startStrategies(const QList<QModelIndex> &selectedIndexes_)
{
	unique_ptr<MapMessage> message(_session->createMapMessage());
	message->setByteProperty("Group", static_cast<unsigned char>(MessageGroup::STRATEGY));
	message->setByteProperty("Type", START_STRATEGY);
	int i = 0;
	for (auto index : selectedIndexes_)
	{
		message->setInt(to_string(i++), index.data(Qt::UserRole).value<std::shared_ptr<StrategyData>>()->strategyId);
	}
	_producer->send(message.get());
}

void StrategyDataModel::stopStrategies(const QList<QModelIndex> &selectedIndexes_)
{
	unique_ptr<MapMessage> message(_session->createMapMessage());
	message->setByteProperty("Group", static_cast<unsigned char>(MessageGroup::STRATEGY));
	message->setByteProperty("Type", STOP_STRATEGY);
	int i = 0;
	for (auto index : selectedIndexes_)
	{
		message->setInt(to_string(i++), index.data(Qt::UserRole).value<std::shared_ptr<StrategyData>>()->strategyId);
	}
	_producer->send(message.get());
}

void StrategyDataModel::stopAllStrategies()
{
	unique_ptr<MapMessage> message(_session->createMapMessage());
	message->setByteProperty("Group", static_cast<unsigned char>(MessageGroup::STRATEGY));
	message->setByteProperty("Type", STOP_STRATEGY);

	int i = 0;
	for (auto pStrategy : _data)
	{
		if (pStrategy->status == StrategyStatus::STARTED)
		{
			message->setInt(to_string(i++), pStrategy->strategyId);
		}
	}
	_producer->send(message.get());
}

void StrategyDataModel::onDataGet(shared_ptr<StrategyData> newStrategy_)
{
	if (_dataMap.contains(newStrategy_->strategyId))
	{
		auto oldStrategy = _dataMap[newStrategy_->strategyId];
		int rowIndex = oldStrategy->index;
		if (oldStrategy->isAlive != newStrategy_->isAlive)
		{
			oldStrategy->isAlive = newStrategy_->isAlive;
			auto modelIndex = index(rowIndex, static_cast<int>(StrategyColumnHeader::IS_ALIVE));
			emit dataChanged(modelIndex, modelIndex);
		}
		if (oldStrategy->portfolioId != newStrategy_->portfolioId)
		{
			oldStrategy->portfolioId = newStrategy_->portfolioId;
			auto modelIndex = index(rowIndex, static_cast<int>(StrategyColumnHeader::PORTFOLIO_ID));
			emit dataChanged(modelIndex, modelIndex);
		}
		if (oldStrategy->priceSuggestor != newStrategy_->priceSuggestor)
		{
			oldStrategy->priceSuggestor = newStrategy_->priceSuggestor;
			auto modelIndex = index(rowIndex, static_cast<int>(StrategyColumnHeader::PRICE_SUGGESTOR));
			emit dataChanged(modelIndex, modelIndex);
		}
		if (oldStrategy->status != newStrategy_->status)
		{
			oldStrategy->status = newStrategy_->status;
			auto modelIndexLeft = index(rowIndex, 0);
			auto modelIndexRight = index(rowIndex, static_cast<int>(StrategyColumnHeader::Count) - 1);
			emit dataChanged(modelIndexLeft, modelIndexRight);
			if (oldStrategy->editWindow)
			{
				auto parameters = oldStrategy->parameters.split(INNER_LEVEL_1_DELIMINATOR);
				auto parameterNames = oldStrategy->parameterNameList.split(INNER_LEVEL_1_DELIMINATOR, QString::SkipEmptyParts);
				oldStrategy->editWindow->setData(parameters, oldStrategy->strategyTypeId, parameterNames);
			}
		}
		if (oldStrategy->strategyTypeId != newStrategy_->strategyTypeId)
		{
			oldStrategy->strategyTypeId = newStrategy_->strategyTypeId;
			auto modelIndex = index(rowIndex, static_cast<int>(StrategyColumnHeader::STRATEGY_TYPE));
			emit dataChanged(modelIndex, modelIndex);
		}
		if (oldStrategy->appliedInstruments != newStrategy_->appliedInstruments)
		{
			oldStrategy->appliedInstruments = newStrategy_->appliedInstruments;
			auto modelIndex = index(rowIndex, static_cast<int>(StrategyColumnHeader::APPLIED_INSTRUMENTS));
			emit dataChanged(modelIndex, modelIndex);
		}
		if (oldStrategy->parameters != newStrategy_->parameters)
		{
			oldStrategy->parameters = newStrategy_->parameters;
			auto modelIndex = index(rowIndex, static_cast<int>(StrategyColumnHeader::PARAMETERS));
			emit dataChanged(modelIndex, modelIndex);
			if (oldStrategy->editWindow)
			{
				auto parameters = oldStrategy->parameters.split(INNER_LEVEL_1_DELIMINATOR);
				auto parameterNames = oldStrategy->parameterNameList.split(INNER_LEVEL_1_DELIMINATOR, QString::SkipEmptyParts);
				oldStrategy->editWindow->setData(parameters, oldStrategy->strategyTypeId, parameterNames);
			}
		}
		if (oldStrategy->level != newStrategy_->level)
		{
			oldStrategy->level = newStrategy_->level;
			auto modelIndex = index(rowIndex, static_cast<int>(StrategyColumnHeader::LEVEL));
			emit dataChanged(modelIndex, modelIndex);
		}
		if (oldStrategy->comments != newStrategy_->comments)
		{
			oldStrategy->comments = newStrategy_->comments;
			auto modelIndex = index(rowIndex, static_cast<int>(StrategyColumnHeader::COMMENTS));
			emit dataChanged(modelIndex, modelIndex);
		}
	}
	else
	{
		beginResetModel();
		int lastRow = _data.size();
		newStrategy_->index = lastRow;
		beginInsertRows(QModelIndex(), lastRow, lastRow);
		_data.push_back(newStrategy_);
		endInsertRows();
		_dataMap.insert(newStrategy_->strategyId, newStrategy_);
		endResetModel();
	}
}

void StrategyDataModel::setupMQSession()
{
	auto settings = new QSettings(CONFIG_FILE_PATH, QSettings::IniFormat);
	_session = MessageService::getInstance().createSession(Session::AUTO_ACKNOWLEDGE);
	_destinationC2S.reset(_session->createQueue(settings->value("MessageService/client_side_demand").toString().toStdString()));
	_destinationS2C.reset(_session->createTopic(settings->value("MessageService/server_side_publish").toString().toStdString()));
	_consumer.reset(_session->createConsumer(_destinationS2C.get(), QString("Group=%1").arg((int)MessageGroup::STRATEGY).toStdString()));
	_consumer->setMessageListener(this);
	//_consumer.reset(_session->createConsumer(_destinationS2C.get()));
	_producer.reset(_session->createProducer(_destinationC2S.get()));
	_producer->setDeliveryMode(DeliveryMode::NON_PERSISTENT);
}

std::shared_ptr<StrategyData> StrategyDataModel::parseMessage(cms::MapMessage const* message_)
{
	auto strategy = make_shared<StrategyData>();
	strategy->strategyId = message_->getInt("strategyId");
	strategy->isAlive = message_->getBoolean("isAlive");
	strategy->portfolioId = message_->getInt("portfolioId");
	strategy->priceSuggestor = static_cast<PriceSuggestor>(message_->getByte("priceSuggestor"));
	strategy->status = static_cast<StrategyStatus>(message_->getByte("strategyStatus"));
	strategy->strategyTypeId = static_cast<StrategyTypeId>(message_->getByte("strategyTypeId"));
	strategy->appliedInstruments = QString::fromStdString(message_->getString("appliedInstruments"));
	strategy->parameters = QString::fromStdString(message_->getString("parameters"));
	strategy->comments = QString::fromStdString(message_->getString("comments"));
	strategy->isQuotingStrategy = message_->getBoolean("isQuotingStrategy");
	strategy->useQuote = message_->getBoolean("useQuote");
	strategy->isQuoteDeleteRequired = message_->getBoolean("isQuoteDeleteRequired");
	strategy->level = message_->getInt("level");
	strategy->parameterNameList = QString::fromStdString(message_->getString("parameternamelist"));
	return strategy;
}

void StrategyDataModel::onMessage(Message const* message_)
{
	MapMessage const* mapMessage = dynamic_cast<MapMessage const*>(message_);
	MessageType type = (MessageType)mapMessage->getByteProperty("Type");
	RespondResult result;
	switch (type)
	{
	case PUBLISH_STRATEGY:
		emit dataReceived(parseMessage(mapMessage));
		break;
	default:
		break;
	}
}

void StrategyDataModel::applyToInstruments(QVector<QString> instrumentIds_, int strategyId_)
{
	unique_ptr<MapMessage> message(_session->createMapMessage());
	message->setByteProperty("Group", static_cast<unsigned char>(MessageGroup::STRATEGY));
	message->setByteProperty("Type", APPLY_STRATEGY);
	message->setInt("strategyId", strategyId_);
	message->setString("appliedInstruments", instrumentIds_.toList().join(INNER_LEVEL_2_DELIMINATOR).toStdString());
	_producer->send(message.get());
}

void StrategyDataModel::unapplyToInstruments(QStringList instrumentIds_, int strategyId_)
{
	unique_ptr<MapMessage> message(_session->createMapMessage());
	message->setByteProperty("Group", static_cast<unsigned char>(MessageGroup::STRATEGY));
	message->setByteProperty("Type", UNAPPLY_STRATEGY);
	message->setInt("strategyId", strategyId_);
	message->setString("unappliedInstruments", instrumentIds_.join(INNER_LEVEL_2_DELIMINATOR).toStdString());
	_producer->send(message.get());
}

void StrategyDataModel::addStrategy(StrategyTypeId strategyTypeId_, PriceSuggestor priceSuggestor_, StrategyStatus strategyStatus_, bool isAlive_, QString parameters_, QString comments_, int level_, int portfolioId_, bool isQuoting_, bool useQuote_, bool isQuoteDeleteRequired_)
{
	unique_ptr<MapMessage> message(_session->createMapMessage());
	message->setByteProperty("Group", static_cast<unsigned char>(MessageGroup::STRATEGY));
	message->setByteProperty("Type", ADD_STRATEGY);
	message->setByte("strategyTypeId", static_cast<unsigned char>(strategyTypeId_));
	message->setByte("priceSuggestor", static_cast<unsigned char>(priceSuggestor_));
	message->setByte("strategyStatus", static_cast<unsigned char>(strategyStatus_));
	message->setBoolean("isAlive", isAlive_);
	message->setString("parameters", parameters_.toStdString());
	message->setString("comments", comments_.toStdString());
	message->setInt("level", level_);
	message->setInt("portfolioId", portfolioId_);
	message->setBoolean("isQuotingStrategy", isQuoting_);
	message->setBoolean("useQuote", useQuote_);
	message->setBoolean("isQuoteDeleteRequired", isQuoteDeleteRequired_);
	_producer->send(message.get());
}

QString StrategyDataModel::getLog()
{
	QString log = "";
	auto title = LOG_DATA_DELIMINATOR
		+ getFixLengthString("StrategyId", 10, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
		+ getFixLengthString("PriceSuggestor", 30, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
		+ getFixLengthString("PortfolioName", 15, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
		+ getFixLengthString("StrategyType", 35, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
		+ getFixLengthString("isAlive", 8, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
		+ getFixLengthString("useQuoteSvc", 11, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
		+ getFixLengthString("doubleQuote", 11, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
		+ getFixLengthString("useDelete", 9, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
		+ getFixLengthString("Level", 8, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
		+ getFixLengthString("Comments", 30, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
		+ getFixLengthString("Parameters", 100, Qt::AlignCenter) + LOG_DATA_DELIMINATOR;
	auto delimeter = getRepeatString('-', title.toLocal8Bit().length());

	log += getFixLengthString("策略参数", title.toLocal8Bit().length(), Qt::AlignCenter) + "\n";
	log += delimeter + "\n" + title + "\n" + delimeter + "\n";

	for (auto pStrategy : _data)
	{
		if (pStrategy->isAlive)
		{
			log += pStrategy->getLog() + "\n";
		}
	}

	log += delimeter + "\n";

	return log;
}

void StrategyDataModel::cleanupWindows()
{
	for (auto pStrategy : _data)
	{
		if (pStrategy->editWindow)
		{
			pStrategy->editWindow->close();
		}
	}
}