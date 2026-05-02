#include "InstrumentDataSourceModel.h"
#include "TreeItem.h"
#include "InstrumentDataModel.h"
#include "MessageService.h"
#include <QMimeData>

#include <QMessageBox>
#include <QCoreApplication>
#include <QAbstractButton>
#include <memory>


void TreeItem<InstrumentTreeItemData>::childSort()
{
	auto lessThan = [](TreeItem *left, TreeItem *right)
	{
		if (left->data().type != right->data().type)
			return left->data().type < right->data().type;
		return left->data().id < right->data().id;
	};
	qSort(_childItems.begin(), _childItems.end(), lessThan);
}

bool InstrumentDataSourceModel::initializeData()
{
	beginResetModel();
	using namespace std;
	_isDataInitialized = false; 
	auto settings = new QSettings(CONFIG_FILE_PATH, QSettings::IniFormat);
	unique_ptr<Session> session(MessageService::getInstance().createSession());
	unique_ptr<Destination> destinationC2S(session->createQueue(settings->value("MessageService/client_side_demand").toString().toStdString()));
	unique_ptr<MapMessage> message(session->createMapMessage());
	message->setByteProperty("Group", static_cast<int>(MessageGroup::INSTRUMENT));
	message->setByteProperty("Type", QUERY_ALL_EXCHANGE_AND_UNDERLYINGS);
	unique_ptr<TemporaryQueue> tmpQueue(session->createTemporaryQueue());
	unique_ptr<MessageConsumer> tmpConsumer(session->createConsumer(tmpQueue.get()));
	unique_ptr<MessageProducer> producer(session->createProducer(destinationC2S.get()));
	producer->setDeliveryMode(DeliveryMode::NON_PERSISTENT);
	message->setCMSReplyTo(tmpQueue.get());
	producer->send(message.get());

	/*QMessageBox messageBox;
	messageBox.setText("Initializing exchange and underlyings...");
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
				for (auto key : message->getMapNames())
				{
					if (key != "IsLast")
					{
						auto pos = key.find(',');
						auto platformId = static_cast<PlatformId>(stoi(key.substr(0, pos)));
						auto exchangeId = static_cast<ExchangeId>(stoi(key.substr(pos+1)));
						auto underlyings = QString::fromStdString(message->getString(key)).split(INNER_LEVEL_1_DELIMINATOR, QString::SkipEmptyParts);
						onDataGet(platformId, exchangeId, underlyings.toVector());
					}
				}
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
		return true;
	}
	else
	{
		endResetModel();
		return false;
	}
}
void InstrumentDataSourceModel::onDataGet(PlatformId platformId, ExchangeId exchangeId_, QVector<QString> const& underlyings_)
{
	_data[PlatformIdText[platformId]][ExchangeIdText[exchangeId_]] = underlyings_;
}

InstrumentDataSourceModel::InstrumentDataSourceModel(QObject *parent)
	: QAbstractItemModel(parent)
{
	InstrumentTreeItemData rootData;
	rootData.type = InstrumentTreeItemType::ROOT;
	_rootItem = new TreeItem<InstrumentTreeItemData>(rootData);

	setupModelData(_rootItem);
	connect(&InstrumentDataModel::getInstance(), &InstrumentDataModel::modelReset, this, &InstrumentDataSourceModel::onSouceModelReset);
	connect(&InstrumentDataModel::getInstance(), &InstrumentDataModel::rowsInserted, this, &InstrumentDataSourceModel::onSouceModelReset);
}

InstrumentDataSourceModel::~InstrumentDataSourceModel()
{
	delete _rootItem;
}

QModelIndex InstrumentDataSourceModel::index(int row, int column, const QModelIndex &parent) const
{
	if (!hasIndex(row, column, parent))
		return QModelIndex();

	TreeItem<InstrumentTreeItemData> *parentItem;

	if (!parent.isValid())
		parentItem = _rootItem;
	else
		parentItem = static_cast<TreeItem<InstrumentTreeItemData>*>(parent.internalPointer());

	TreeItem<InstrumentTreeItemData> *childItem = parentItem->child(row);
	if (childItem)
		return createIndex(row, column, childItem);
	else
		return QModelIndex();
}

QModelIndex InstrumentDataSourceModel::parent(const QModelIndex &index) const
{
	if (!index.isValid())
		return QModelIndex();

	TreeItem<InstrumentTreeItemData> *childItem = static_cast<TreeItem<InstrumentTreeItemData>*>(index.internalPointer());
	TreeItem<InstrumentTreeItemData> *parentItem = childItem->parentItem();

	if (parentItem == _rootItem)
		return QModelIndex();

	return createIndex(parentItem->row(), 0, parentItem);
}

int InstrumentDataSourceModel::rowCount(const QModelIndex &parent) const
{
	TreeItem<InstrumentTreeItemData> *parentItem;
	if (parent.column() > 0)
		return 0;

	if (!parent.isValid())
		parentItem = _rootItem;
	else
		parentItem = static_cast<TreeItem<InstrumentTreeItemData>*>(parent.internalPointer());

	return parentItem->childCount();
}

int InstrumentDataSourceModel::columnCount(const QModelIndex &parent) const
{
	return 1;
}

QVariant InstrumentDataSourceModel::data(const QModelIndex &index, int role) const
{
	if (!index.isValid())
		return QVariant();

	if (role != Qt::DisplayRole)
		return QVariant();

	TreeItem<InstrumentTreeItemData> *item = static_cast<TreeItem<InstrumentTreeItemData>*>(index.internalPointer());

	auto itemData = item->data();
	switch (itemData.type)
	{
	case InstrumentTreeItemType::EXCHANGE:
		return ExchangeIdText[static_cast<ExchangeId>(itemData.id.toInt())];
	case InstrumentTreeItemType::KIND:
		return CallPutText[static_cast<CallPut>(itemData.id.toInt())];
	case InstrumentTreeItemType::STRIKE:
		return (double)itemData.id.toInt() / itemData.data->minTickMultiplier;
	default:
		return itemData.id;
		break;
	}
	return itemData.id;
}

Qt::ItemFlags InstrumentDataSourceModel::flags(const QModelIndex &index) const
{
	if (!index.isValid())
		return 0;

	return QAbstractItemModel::flags(index) | Qt::ItemIsDragEnabled;
}

QVariant InstrumentDataSourceModel::headerData(int section, Qt::Orientation orientation, int role) const
{
	//if (orientation == Qt::Horizontal && role == Qt::DisplayRole)
	//	return _headers[section];

	return QVariant();
}

bool InstrumentDataSourceModel::hasChildren(const QModelIndex &parent) const
{
	if (!parent.isValid())
		return true;
	return rowCount(parent) != 0;
}

void InstrumentDataSourceModel::setupModelData(TreeItem<InstrumentTreeItemData> *root)
{
	auto &instruments = InstrumentDataModel::getInstance().data();
	for (auto& instrument : instruments)
	{

		TreeItem<InstrumentTreeItemData> *exchangeNode = nullptr;
		for (auto child : root->_childItems)
		{
			if (child->data().type == InstrumentTreeItemType::EXCHANGE && static_cast<ExchangeId>(child->data().id.toInt()) == instrument->exchangeId)
			{
				exchangeNode = child;
				break;
			}
		}
		if (exchangeNode == nullptr)
		{
			InstrumentTreeItemData data;
			data.type = InstrumentTreeItemType::EXCHANGE;
			data.id = static_cast<int>(instrument->exchangeId);
			exchangeNode = new TreeItem<InstrumentTreeItemData>(data, root);
			root->appendChild(exchangeNode);
		}

		TreeItem<InstrumentTreeItemData> *underlyingNode = nullptr;
		for(auto child : exchangeNode->_childItems)
		{
			if (child->data().id.toString() == instrument->underlyingId  && child->data().type == InstrumentTreeItemType::UNDERLYING)
			{
				underlyingNode = child;
				break;
			}
		}
		if (underlyingNode == nullptr)
		{
			InstrumentTreeItemData data;
			data.type = InstrumentTreeItemType::UNDERLYING;
			data.id = instrument->underlyingId;
			underlyingNode = new TreeItem<InstrumentTreeItemData>(data, exchangeNode);
			exchangeNode->appendChild(underlyingNode);
		}
		
		if (instrument->instrumentType == InstrumentType::ETF 
			|| instrument->instrumentType == InstrumentType::Stock 
			|| instrument->instrumentType == InstrumentType::Index
			|| instrument->instrumentType == InstrumentType::EFP)
		{
			InstrumentTreeItemData data;
			data.type = InstrumentTreeItemType::STOCK;
			data.id = instrument->underlyingId;
			data.data = instrument;
			TreeItem<InstrumentTreeItemData> *stockNode = new TreeItem<InstrumentTreeItemData>(data, underlyingNode);
			underlyingNode->appendChild(stockNode);
			continue;
		}

		TreeItem<InstrumentTreeItemData> *expiryNode = nullptr;
		for(auto child: underlyingNode->_childItems)
		{
			if (child->data().type == InstrumentTreeItemType::EXPIRY && child->data().id.toDate() == instrument->expiryDate)
			{
				expiryNode = child;
				break;
			}
		}
		if (expiryNode == nullptr)
		{
			InstrumentTreeItemData data;
			data.type = InstrumentTreeItemType::EXPIRY;
			data.id = instrument->expiryDate;
			expiryNode = new TreeItem<InstrumentTreeItemData>(data, underlyingNode);
			underlyingNode->appendChild(expiryNode);
		}

		if (instrument->strike == 0)
		{
			InstrumentTreeItemData data;
			data.type = InstrumentTreeItemType::FUTURE;
			data.id = instrument->instrumentId;
			data.data = instrument;
			auto futureNode = new TreeItem<InstrumentTreeItemData>(data, expiryNode);
			expiryNode->appendChild(futureNode);
			continue;
		}

		//TreeItem<InstrumentTreeItemData> *strikeNode = nullptr;
		//for(auto child : expiryNode->_childItems)
		//{
		//	if (child->data().type == InstrumentTreeItemType::STRIKE && child->data().id.toInt() == instrument->strike)
		//	{
		//		strikeNode = child;
		//		break;
		//	}
		//}
		//if (strikeNode == nullptr)
		//{
		//	InstrumentTreeItemData data;
		//	data.type = InstrumentTreeItemType::STRIKE;
		//	data.id = instrument->strike;
		//	data.data = &instrument;
		//	strikeNode = new TreeItem<InstrumentTreeItemData>(data, expiryNode);
		//	expiryNode->appendChild(strikeNode);
		//}

		TreeItem<InstrumentTreeItemData> *kindNode = nullptr;
		for(auto child:expiryNode->_childItems)
		{
			if (child->data().type == InstrumentTreeItemType::KIND && static_cast<CallPut>(child->data().id.toInt()) == instrument->kind)
			{
				kindNode = child;
				break;
			}
		}
		if (kindNode == nullptr)
		{
			InstrumentTreeItemData data;
			data.type = InstrumentTreeItemType::KIND;
			data.id = static_cast<int>(instrument->kind);
			kindNode = new TreeItem<InstrumentTreeItemData>(data, expiryNode);
			expiryNode->appendChild(kindNode);
		}

		TreeItem<InstrumentTreeItemData> *optionNode = nullptr;
		for(auto child : kindNode->_childItems)
		{
			if (child->data().type == InstrumentTreeItemType::OPTION && child->data().id.toString() == instrument->instrumentId)
			{
				break;
			}
		}
		if (optionNode == nullptr)
		{
			InstrumentTreeItemData data;
			data.type = InstrumentTreeItemType::OPTION;
			data.id = QString("%1 %2%3%4").arg(instrument->underlyingId).arg(instrument->expiryDate.toString("yyMM")).arg(instrument->kind == CallPut::CALL ? "C" : "P").arg(QString::number((double)instrument->strike / instrument->minTickMultiplier, 'f', 4));
			data.data = instrument;
			optionNode = new TreeItem<InstrumentTreeItemData>(data, kindNode);
			kindNode->appendChild(optionNode);
		}
	}
	std::function<void(TreeItem<InstrumentTreeItemData>*)> sortChild;
	sortChild = [&sortChild](TreeItem<InstrumentTreeItemData> *node)
	{
		node->childSort();
		for(auto child : node->_childItems)
		{
			sortChild(child);
		}
	};
	sortChild(root);

}

void InstrumentDataSourceModel::onSouceModelReset()
{
	beginResetModel();
	InstrumentTreeItemData rootData;
	delete _rootItem;
	rootData.type = InstrumentTreeItemType::ROOT;
	_rootItem = new TreeItem<InstrumentTreeItemData>(rootData);
	setupModelData(_rootItem);
	endResetModel();
}


QStringList InstrumentDataSourceModel::mimeTypes() const
{
	QStringList types;
	types << "text/plain";
	return types;
}

QMimeData *InstrumentDataSourceModel::mimeData(const QModelIndexList &indexes) const
{
	QMimeData *mimeData = new QMimeData();
	QStringList instrumentIds;
	for (auto index : indexes)
	{
		if (!index.isValid()) continue;
		auto node = static_cast<TreeItem<InstrumentTreeItemData>*>(index.internalPointer());
		auto allLeafItems = node->allLeafItems();
		for (auto leaf : allLeafItems)
		{
			instrumentIds << leaf->data().data->instrumentId;
		}
	}
	instrumentIds.removeDuplicates();
	mimeData->setText(instrumentIds.join(';'));
	return mimeData;
}