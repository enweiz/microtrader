#include "PortfolioDataModel.h"
#include "MessageService.h"

#include <QMessageBox>
#include <QEventLoop>
#include <QSettings>
#include <QAbstractButton>
#include <QCoreApplication>

using namespace std;
using namespace cms;

const QMap<PortfolioColumnHeader, QString> PortfolioDataModel::headerText
{
	{ PortfolioColumnHeader::PORTFOLIO_ID, "Portfolio ID" },
	{ PortfolioColumnHeader::PORTFOLIO_NAME, "Portfolio Name" },
};

PortfolioDataModel::PortfolioDataModel(QObject *parent) : QAbstractTableModel(parent)
{
	setupMQSession();
};

void PortfolioDataModel::setupMQSession()
{
	auto settings = new QSettings(CONFIG_FILE_PATH, QSettings::IniFormat);
	_session = MessageService::getInstance().createSession(Session::AUTO_ACKNOWLEDGE);
	_destinationC2S.reset(_session->createQueue(settings->value("MessageService/client_side_demand").toString().toStdString()));
	_destinationS2C.reset(_session->createTopic(settings->value("MessageService/server_side_publish").toString().toStdString()));
	_consumer.reset(_session->createConsumer(_destinationS2C.get(), "Group=0"));
	_producer.reset(_session->createProducer(_destinationC2S.get()));
	_producer->setDeliveryMode(DeliveryMode::PERSISTENT);
}

PortfolioData PortfolioDataModel::parseMessage(cms::MapMessage const* mapMessage_)
{
	PortfolioData portfolio;
	portfolio.portfolioId = mapMessage_->getInt("Id");
	portfolio.portfolioName = QString::fromStdString(mapMessage_->getString("Name"));
	return portfolio;
}

void PortfolioDataModel::onMessage(Message const* message_)
{
	MapMessage const* mapMessage = dynamic_cast<MapMessage const*>(message_);
	MessageType type = (MessageType)mapMessage->getByteProperty("Type");
	switch (type)
	{
	case PUBLISH_PORTFOLIO:
		emit onDataGet(parseMessage(mapMessage));
		break;
	default:
		break;
	}
}

bool PortfolioDataModel::initializeData()
{
	beginResetModel();
	_data.clear();
	_dataMap.clear();

	unique_ptr<MapMessage> message(_session->createMapMessage());
	message->setByteProperty("Group", 0);
	message->setByteProperty("Type", QUERY_ALL_PORTFOLIOS);
	unique_ptr<TemporaryQueue> tmpQueue(_session->createTemporaryQueue());
	unique_ptr<MessageConsumer> tmpConsumer(_session->createConsumer(tmpQueue.get()));
	auto listener = tmpConsumer->getMessageListener();
	message->setCMSReplyTo(tmpQueue.get());
	_producer->send(message.get());
	string messageId = message->getCMSMessageID();

	/*QMessageBox messageBox;
	messageBox.setText("Initializing Portfolio...");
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
		//QMessageBox::warning(0, "IllegalStateException", e.what(), QMessageBox::Ok);
		return false;
	}
	if (isLast)
	{
		_isDataInitialized = true;
		endResetModel();
		_consumer->setMessageListener(this);
		return true;
	}
	else
	{
		endResetModel();
		return false;
	}
}

int PortfolioDataModel::rowCount(const QModelIndex &parent) const
{
	return _data.size();
}

int PortfolioDataModel::columnCount(const QModelIndex &parent) const
{
	return static_cast<int>(PortfolioColumnHeader::Count);
}

QVariant PortfolioDataModel::data(const QModelIndex &index, int role) const
{
	if (role == Qt::DisplayRole || role == Qt::EditRole)
	{
		auto column = static_cast<PortfolioColumnHeader>(index.column());
		auto rowData = _data[index.row()];
		switch (column)
		{
		case PortfolioColumnHeader::PORTFOLIO_ID:
			return rowData.portfolioId;
		case PortfolioColumnHeader::PORTFOLIO_NAME:
			return rowData.portfolioName;
		default:
			break;
		}
	}
	return QVariant();
}

QVariant PortfolioDataModel::headerData(int section, Qt::Orientation orientation, int role) const
{
	if (orientation == Qt::Horizontal)
	{
		if (role == Qt::DisplayRole)
			return headerText[static_cast<PortfolioColumnHeader>(section)];
	}
	return QVariant();
}

bool PortfolioDataModel::setData(const QModelIndex &index, const QVariant &value, int role)
{
	if (role == Qt::EditRole)
	{
		auto column = static_cast<PortfolioColumnHeader>(index.column());
		auto &rowData = _data[index.row()];
		QVariant oldValue;
		switch (column)
		{
		case PortfolioColumnHeader::PORTFOLIO_NAME:
			oldValue = rowData.portfolioName;
			rowData.portfolioName = value.toString();
			break;
		default:
			break;
		}
		unique_ptr<MapMessage> message(_session->createMapMessage());
		message->setByteProperty("Group", 0);
		message->setByteProperty("Type", UPDATE_PORTFOLIO);
		message->setInt("Id", rowData.portfolioId);
		message->setString("Name", rowData.portfolioName.toStdString());
		_producer->send(message.get());
		return true;
	}
	return false;
}


void PortfolioDataModel::addPortfolio(QString portfolioName_)
{
	unique_ptr<MapMessage> message(_session->createMapMessage());
	message->setByteProperty("Group", 0);
	message->setByteProperty("Type", ADD_PORTFOLIO);
	message->setInt("Id", -1);
	message->setString("Name", portfolioName_.toStdString());
	_producer->send(message.get());
}

Qt::ItemFlags PortfolioDataModel::flags(const QModelIndex &index) const
{
	switch (static_cast<PortfolioColumnHeader>(index.column()))
	{
	case PortfolioColumnHeader::PORTFOLIO_NAME:
		return QAbstractTableModel::flags(index) | Qt::ItemIsEditable;
	default:
		return QAbstractTableModel::flags(index);
	}
}

void PortfolioDataModel::onDataGet(PortfolioData const& newPortfolio_)
{
	if (_dataMap.contains(newPortfolio_.portfolioId))
	{
		int rowIndex = _dataMap[newPortfolio_.portfolioId];
		PortfolioData &oldPortfolio = _data[rowIndex];
		if (oldPortfolio.portfolioName != newPortfolio_.portfolioName)
		{
			oldPortfolio.portfolioName = newPortfolio_.portfolioName;
			auto modelIndex = index(rowIndex, static_cast<int>(PortfolioColumnHeader::PORTFOLIO_NAME));
			emit dataChanged(modelIndex, modelIndex);
		}
	}
	else
	{
		int lastRow = _data.size();
		beginInsertRows(QModelIndex(), lastRow, lastRow);
		_data.push_back(newPortfolio_);
		endInsertRows();
		_dataMap.insert(newPortfolio_.portfolioId, lastRow);
		_nameToIdMap.insert(newPortfolio_.portfolioName, newPortfolio_.portfolioId);
	}
}

int PortfolioDataModel::getPortfolioIdByName(QString portfolioName_)
{
	if (_nameToIdMap.contains(portfolioName_))
	{
		return _nameToIdMap[portfolioName_];
	}
	return -1;
}

