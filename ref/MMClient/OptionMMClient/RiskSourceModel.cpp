#include "RiskSourceModel.h"
#include "TreeItem.h"
#include "InstrumentDataModel.h"
#include "PortfolioDataModel.h"
#include "Functions.h"
#include "MessageService.h"
#include "RiskMatrix.h"
#include "OptionPricingUtilities.h"
#include "OrderDataModel.h"

#include <QMessageBox>
#include <QCoreApplication>
#include <QAbstractButton>
#include <memory>
#include <QSettings>

using namespace std;

QMap<RiskDataNew::Type, QString> RiskDataNew::typeText
{
	{Type::PORTFOLIO, "Portfolio"},
	{Type::EXCHANGE, "Exchange"},
	{Type::UNDERLYING, "Underlying"},
	{Type::EXPIRY, "Expiry"},
	{Type::INSTRUMENT, "Instrument"},
};

QString RiskDataNew::getLog()
{
	QString log = LOG_DATA_DELIMINATOR;

	if (type == RiskDataNew::Type::PORTFOLIO)
		log += getFixLengthString(PortfolioDataModel::getInstance().getPortfolioById(portfolioId)->portfolioName, 15, Qt::AlignLeft);
	else if (type == RiskDataNew::Type::EXCHANGE)
		log += getFixLengthString(" " + ExchangeIdText[exchangeId], 15, Qt::AlignLeft);
	else if (type == RiskDataNew::Type::UNDERLYING)
		log += getFixLengthString("  " + underlyingId, 15, Qt::AlignLeft);
	else if (type == RiskDataNew::Type::EXPIRY)
		log += getFixLengthString(expiryDate.toString("yyyy-MM-dd"), 15, Qt::AlignCenter);
	else if (type == RiskDataNew::Type::INSTRUMENT)
		log += getFixLengthString(instrumentId, 15, Qt::AlignRight);
	log += LOG_DATA_DELIMINATOR;

	log += getFixLengthString(QString::number(longPosition - shortPosition), 8, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
	log += getFixLengthString(QString::number(longPosition), 8, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
	log += getFixLengthString(QString::number(shortPosition), 8, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
	log += getFixLengthString(QString::number(static_cast<int>(round(skewCashDelta))), 12, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
	log += getFixLengthString(QString::number(static_cast<int>(round(skewCashGamma))), 12, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
	log += getFixLengthString(QString::number(static_cast<int>(round(vega))), 12, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
	log += getFixLengthString(QString::number(static_cast<int>(round(theta))), 12, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
	log += getFixLengthString(QString::number(static_cast<int>(round(theoreticalTradingPnl))), 12, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
	log += getFixLengthString(QString::number(static_cast<int>(round(theoreticalBeforeResetPositionPnL))), 12, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
	log += getFixLengthString(QString::number(static_cast<int>(round(theoreticalAfterResetTradingPnL))), 12, Qt::AlignRight) + LOG_DATA_DELIMINATOR;

	return log;
}

void TreeItem<RiskDataNew>::updateData()
{
	if (_itemData.type == RiskDataNew::Type::INSTRUMENT)
		return;

	if (_itemData.type == RiskDataNew::Type::PORTFOLIO || _itemData.type == RiskDataNew::Type::EXCHANGE)
	{
		/*double marketPositionPnl = 0;
		double marketTradingPnl = 0;
		double theoreticalPositionPnl = 0;*/
		double theoreticalTradingPnl = 0;
		double theoreticalBeforeResetPositionPnL = 0;
		double theoreticalAfterResetTradingPnL = 0;
		for(auto child : _childItems)
		{
			/*marketPositionPnl += child->_itemData.marketPositionPnl;
			marketTradingPnl += child->_itemData.marketTradingPnl;
			theoreticalPositionPnl += child->_itemData.theoreticalPositionPnl;*/
			theoreticalTradingPnl += child->_itemData.theoreticalTradingPnl;
			theoreticalBeforeResetPositionPnL += child->_itemData.theoreticalBeforeResetPositionPnL;
			theoreticalAfterResetTradingPnL += child->_itemData.theoreticalAfterResetTradingPnL;
		}
		/*_itemData.marketPositionPnl = marketPositionPnl;
		_itemData.marketTradingPnl = marketTradingPnl;
		_itemData.theoreticalPositionPnl = theoreticalPositionPnl;*/
		_itemData.theoreticalTradingPnl = theoreticalTradingPnl;
		_itemData.theoreticalBeforeResetPositionPnL = theoreticalBeforeResetPositionPnL;
		_itemData.theoreticalAfterResetTradingPnL = theoreticalAfterResetTradingPnL;
	}
	else
	{
		if (_itemData.type == RiskDataNew::Type::EXPIRY)
		{
			// 可能期限下挂期货、期货下挂期权
			int longPosition = 0;
			int shortPosition = 0;
			for (auto child : _childItems)
			{
				longPosition += child->_itemData.longPosition;
				shortPosition += child->_itemData.shortPosition;
				if (!child->_childItems.isEmpty())
				{
					for (auto child2 : child->_childItems) {
						longPosition += child2->_itemData.longPosition;
						shortPosition += child2->_itemData.shortPosition; 
					} 
				}
			}
			_itemData.longPosition = longPosition;
			_itemData.shortPosition = shortPosition; 

		}else if ( _itemData.type == RiskDataNew::Type::UNDERLYING
			|| _itemData.type == RiskDataNew::Type::RESPONDINGS)
		{
			int longPosition = 0;
			int shortPosition = 0;
			for(auto child : _childItems)
			{
				longPosition += child->_itemData.longPosition;
				shortPosition += child->_itemData.shortPosition;
			}
			_itemData.longPosition = longPosition;
			_itemData.shortPosition = shortPosition;
		}
		/*double marketPositionPnl = 0;
		double marketTradingPnl = 0;
		double theoreticalPositionPnl = 0;*/
		double theoreticalTradingPnl = 0;
		double skewCashDelta = 0;
		double skewCashGamma = 0;
		double vega = 0;
		double theta = 0;
		//double slope = 0;
		double theoreticalBeforeResetPositionPnL = 0;
		double theoreticalAfterResetTradingPnL = 0;

		if (_itemData.type == RiskDataNew::Type::EXPIRY) {
			for (auto child : _childItems)
			{
				/*marketPositionPnl += child->_itemData.marketPositionPnl;
				marketTradingPnl += child->_itemData.marketTradingPnl;
				theoreticalPositionPnl += child->_itemData.theoreticalPositionPnl;*/
				theoreticalTradingPnl += child->_itemData.theoreticalTradingPnl;
				theoreticalBeforeResetPositionPnL += child->_itemData.theoreticalBeforeResetPositionPnL;
				theoreticalAfterResetTradingPnL += child->_itemData.theoreticalAfterResetTradingPnL;
				skewCashDelta += child->_itemData.skewCashDelta;
				skewCashGamma += child->_itemData.skewCashGamma;
				vega += child->_itemData.vega;
				theta += child->_itemData.theta;
				//slope += child->_itemData.slope;
				if (!child->_childItems.isEmpty())
				{
					for (auto child2 : child->_childItems) {
						/*marketPositionPnl += child2->_itemData.marketPositionPnl;
						marketTradingPnl += child2->_itemData.marketTradingPnl;
						theoreticalPositionPnl += child2->_itemData.theoreticalPositionPnl;*/
						theoreticalTradingPnl += child2->_itemData.theoreticalTradingPnl;
						theoreticalBeforeResetPositionPnL += child2->_itemData.theoreticalBeforeResetPositionPnL;
						theoreticalAfterResetTradingPnL += child2->_itemData.theoreticalAfterResetTradingPnL;
						skewCashDelta += child2->_itemData.skewCashDelta;
						skewCashGamma += child2->_itemData.skewCashGamma;
						vega += child2->_itemData.vega;
						theta += child2->_itemData.theta;
						//slope += child2->_itemData.slope;
					}
				}
			}

		}
		else {
			for (auto child : _childItems)
			{
				/*marketPositionPnl += child->_itemData.marketPositionPnl;
				marketTradingPnl += child->_itemData.marketTradingPnl;
				theoreticalPositionPnl += child->_itemData.theoreticalPositionPnl;*/
				theoreticalTradingPnl += child->_itemData.theoreticalTradingPnl;
				theoreticalBeforeResetPositionPnL += child->_itemData.theoreticalBeforeResetPositionPnL;
				theoreticalAfterResetTradingPnL += child->_itemData.theoreticalAfterResetTradingPnL;
				skewCashDelta += child->_itemData.skewCashDelta;
				skewCashGamma += child->_itemData.skewCashGamma;
				vega += child->_itemData.vega;
				theta += child->_itemData.theta;
				//slope += child->_itemData.slope;
			} 
		}
		_itemData.theoreticalBeforeResetPositionPnL = theoreticalBeforeResetPositionPnL;
		_itemData.theoreticalAfterResetTradingPnL = theoreticalAfterResetTradingPnL;
		/*_itemData.marketPositionPnl = marketPositionPnl;
		_itemData.marketTradingPnl = marketTradingPnl;
		_itemData.theoreticalPositionPnl = theoreticalPositionPnl;*/
		_itemData.theoreticalTradingPnl = theoreticalTradingPnl;
		_itemData.skewCashDelta = skewCashDelta;
		_itemData.skewCashGamma = skewCashGamma;
		_itemData.vega = vega;
		_itemData.theta = theta;
		//_itemData.slope = slope;
	}
}

RiskSourceModel::RiskSourceModel(QObject *parent)
	: QAbstractItemModel(parent)
{
	setupMQSession();
	initializeColor();
	_data = new TreeItem<RiskDataNew>(RiskDataNew());
	_updateTimer = new QTimer;
	_updateTimer->setInterval(500);
	connect(_updateTimer, &QTimer::timeout, this, &RiskSourceModel::updateData);
	_updateTimer->start();
	auto instrumentDataModel = &InstrumentDataModel::getInstance();
	auto portfolioDataModel = &PortfolioDataModel::getInstance();
	connect(instrumentDataModel, &InstrumentDataModel::modelReset, this, &RiskSourceModel::rebuildRiskTree);
	connect(instrumentDataModel, &InstrumentDataModel::rowsInserted, this, &RiskSourceModel::rebuildRiskTree);
	connect(instrumentDataModel, &InstrumentDataModel::rowsRemoved, this, &RiskSourceModel::rebuildRiskTree);
	connect(instrumentDataModel, &InstrumentDataModel::baseInstrumentTreeChanged, this, &RiskSourceModel::rebuildRiskTree);
	connect(instrumentDataModel, &InstrumentDataModel::respondingdChanged, this, &RiskSourceModel::rebuildRiskTree);
	connect(portfolioDataModel, &InstrumentDataModel::modelReset, this, &RiskSourceModel::rebuildRiskTree);
	connect(portfolioDataModel, &InstrumentDataModel::rowsInserted, this, &RiskSourceModel::rebuildRiskTree);
	connect(portfolioDataModel, &InstrumentDataModel::rowsRemoved, this, &RiskSourceModel::rebuildRiskTree);

	// 参考股票版 [8/3/2020 liujl5]
	qRegisterMetaType<QMap<QString, std::vector<int>>>("QMap<QString, std::vector<int>>");
	connect(this, &RiskSourceModel::dataGot, this, &RiskSourceModel::onDataGet, Qt::QueuedConnection);
	connect(this, &RiskSourceModel::dataRiskMatrixGot, this, &RiskSourceModel::onRiskMatrixGet, Qt::QueuedConnection);
	connect(this, &RiskSourceModel::dataRiskMatrixDetailGot, this, &RiskSourceModel::onRiskMatrixDetailGet, Qt::QueuedConnection);
	 

	QSettings riskAdjustments(CONFIG_FILE_PATH, QSettings::IniFormat);
	riskAdjustments.beginGroup("RiskAdjustment");
	for (auto key : riskAdjustments.childKeys())
	{
		_pnlAdjustMap[key] = riskAdjustments.value(key).toDouble();
	}
	riskAdjustments.endGroup();
	 
	_dark_f.setFamily("Microsoft YaHei");
	_dark_f.setPointSize(9); 
	_dark_f.setBold(true);
}

RiskSourceModel::~RiskSourceModel()
{
	delete _data;
}

const QVector<QString> RiskSourceModel::_headers
{
	"",
	"Net Pos",
	"Long Pos",
	"Short Pos",
	"CashDelta",
	"CashGamma",
	"Vega",
	"Theta",
	"SlopeRisk",
	"DayP(mkt)",
	"DayT(mkt)",
	"DayP(theo)",
	"DayT(theo)",
	"ResetP Chg.(theo)",
	"ResetT(theo)",
	"PnL Adj."
};

QModelIndex RiskSourceModel::index(int row, int column, const QModelIndex &parent) const
{
	if (!hasIndex(row, column, parent))
		return QModelIndex();

	TreeItem<RiskDataNew> *parentItem;

	if (!parent.isValid())
		parentItem = _data;
	else
		parentItem = static_cast<TreeItem<RiskDataNew>*>(parent.internalPointer());

	TreeItem<RiskDataNew> *childItem = parentItem->child(row);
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

QModelIndex RiskSourceModel::parent(const QModelIndex &index) const
{
	if (!index.isValid())
		return QModelIndex();

	TreeItem<RiskDataNew> *childItem = static_cast<TreeItem<RiskDataNew>*>(index.internalPointer());
	TreeItem<RiskDataNew> *parentItem = childItem->parentItem();

	if (parentItem == _data)
		return QModelIndex();

	return createIndex(parentItem->row(), 0, parentItem);
}

int RiskSourceModel::rowCount(const QModelIndex &parent) const
{
	TreeItem<RiskDataNew> *parentItem;
	if (parent.column() > 0)
		return 0;

	if (!parent.isValid())
		parentItem = _data;
	else
		parentItem = static_cast<TreeItem<RiskDataNew>*>(parent.internalPointer());

	return parentItem->childCount();
}

int RiskSourceModel::columnCount(const QModelIndex &parent) const
{
	return static_cast<int>(RiskColumn::COUNT);
}

QVariant RiskSourceModel::data(const QModelIndex &index, int role) const
{
	if (!index.isValid())
		return QVariant();

	TreeItem<RiskDataNew> *item = static_cast<TreeItem<RiskDataNew>*>(index.internalPointer());
	auto data = item->data();

	switch (role)
	{
	case Qt::DisplayRole:
		switch (static_cast<RiskColumn>(index.column()))
		{
		case RiskColumn::ID:
			if (data.type == RiskDataNew::Type::EXCHANGE)
				return ExchangeIdText[data.exchangeId];
			else if (data.type == RiskDataNew::Type::PORTFOLIO)
				return PortfolioDataModel::getInstance().getPortfolioById(data.portfolioId)->portfolioName;
			else if (data.type == RiskDataNew::Type::UNDERLYING)
				return data.underlyingId;
			else if (data.type == RiskDataNew::Type::EXPIRY)
				return data.expiryDate.toString("yyyy-MM-dd");
			else if (data.type == RiskDataNew::Type::INSTRUMENT)
				return data.instrumentId;
			else if (data.type == RiskDataNew::Type::RESPONDINGS)
				return tr("<Respondings>"); 
			break;
		case RiskColumn::NETPOSITION:
			return data.longPosition - data.shortPosition;
		case RiskColumn::LONGPOSITION:
			return data.longPosition;
		case RiskColumn::SHORTPOSITION:
			return data.shortPosition;
		case RiskColumn::SKEWCASHDELTA:
			return static_cast<int>(round(data.skewCashDelta));
		case RiskColumn::SKEWCASHGAMMA:
			return static_cast<int>(round(data.skewCashGamma));
		case RiskColumn::VEGA:
			return static_cast<int>(round(data.vega));
		case RiskColumn::THETA:
			return static_cast<int>(round(data.theta));
		/*case RiskColumn::SLOPE:
			return data.slope;
		case RiskColumn::MARKETPOSITIONPNL:
			return data.marketPositionPnl;
		case RiskColumn::MARKETTRADINGPNL:
			return data.marketTradingPnl;
		case RiskColumn::THEORETICALPOSITIONPNL:
			return data.theoreticalPositionPnl;*/
		case RiskColumn::THEORETICALTRADINGPNL:
			return static_cast<int>(round(data.theoreticalTradingPnl));
		case RiskColumn::THEORETICALPRERESETPOSITIONPNL:
			return static_cast<int>(round(data.theoreticalBeforeResetPositionPnL));
		case RiskColumn::THEORETICALPRORESETTRADINGPNL:
			return static_cast<int>(round(data.theoreticalAfterResetTradingPnL));
		case RiskColumn::PNLADJUSTMENT:
			if (data.type == RiskDataNew::Type::INSTRUMENT)
			{
				return RiskSourceModel::getInstance().getInstrumentPnlAdjustment(data.instrumentId);
			}
			break;
		default:
			return QVariant();
		}
		break;
	case Qt::TextColorRole:
	{
		// 期货只有单边单时变红
		QString futureInstrumentId = "";
		if (data.type == RiskDataNew::Type::EXPIRY)
		{
			if (auto pIns = InstrumentDataModel::getInstance().getFutureInstrumentForExpiry(data.exchangeId, data.underlyingId, data.expiryDate);
				pIns)
			{
				futureInstrumentId = pIns->instrumentId;
			}
		}
		else if (data.type == RiskDataNew::Type::INSTRUMENT)
		{
			if (auto pIns = InstrumentDataModel::getInstance().getInstrumentById(data.instrumentId);
				pIns && pIns->instrumentType == InstrumentType::Futures)
			{
				futureInstrumentId = data.instrumentId;
			}
		}
		if (!futureInstrumentId.isEmpty())
		{
			if (auto& orders = OrderDataModel::getInstance().getUnfinishedOrders(futureInstrumentId); orders.size())
			{
				bool bidFlag = false, askFlag = false;
				for (auto& order : orders)
				{
					bidFlag |= order->longShort == LongShort::LONG;
					askFlag |= order->longShort == LongShort::SHORT;
				}
				if (!bidFlag || !askFlag) return QColor(Qt::red);
			}
		}
		return getTextColorByColumn(index.column());
	}
	break;
	case Qt::FontRole:
	{
		if (data.type == RiskDataNew::Type::UNDERLYING
			&& index.column()!= 0) {
			return _dark_f;
		}

	}
	break;
	case Qt::BackgroundColorRole:
		return getBackgroundColorByColumn(index.column());
		break;
	case Qt::UserRole:
		return QVariant::fromValue(item);
		break;
	default:
		break;
	}
	return QVariant();
}

Qt::ItemFlags RiskSourceModel::flags(const QModelIndex &index) const
{
	if (!index.isValid())
		return 0;

	return QAbstractItemModel::flags(index);
}

QVariant RiskSourceModel::headerData(int section, Qt::Orientation orientation, int role) const
{
	if (orientation == Qt::Horizontal && role == Qt::DisplayRole)
	{
		if (section < 0 || section >= static_cast<int>(RiskColumn::COUNT))
			return QVariant();
		auto headerCount = static_cast<RiskColumn>(section);
		return _columnHeader[headerCount];
	}

	return QVariant();
}

bool RiskSourceModel::hasChildren(const QModelIndex &parent) const
{
	if (!parent.isValid())
		return true;
	return rowCount(parent) != 0;
}

const QVector<QString>& RiskSourceModel::getColumnHeaders()
{
	return _headers;
}

bool RiskSourceModel::initializeData()
{
	beginResetModel();

	rebuildRiskTree();
	unique_ptr<MapMessage> message(_session->createMapMessage());
	message->setByteProperty("Group", static_cast<int>(MessageGroup::RISK));
	message->setByteProperty("Type", QUERY_ALL_RISKS);
	unique_ptr<TemporaryQueue> tmpQueue(_session->createTemporaryQueue());
	unique_ptr<MessageConsumer> tmpConsumer(_session->createConsumer(tmpQueue.get()));
	message->setCMSReplyTo(tmpQueue.get());
	_producer->send(message.get());

	//QMessageBox messageBox;
	//messageBox.setText("Initializing Risks...");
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
		//QMessageBox::warning(0, "IllegalStateException", e.what(), QMessageBox::Ok);
		return false;
	}
	if (isLast)
	{
		_isDataInitialized = true;
		std::function<void(TreeItem<RiskDataNew>*)> sortChild;
		sortChild = [&sortChild](TreeItem<RiskDataNew> *node)
		{
			node->childSort();
			for(auto child : node->_childItems)
			{
				sortChild(child);
			}
		};
		sortChild(_data);
		endResetModel();

		_saveRiskSnapshotTimer = new QTimer;
		_saveRiskSnapshotTimer->setInterval(1000);
		connect(_saveRiskSnapshotTimer, &QTimer::timeout, this, &RiskSourceModel::saveData);
		_saveRiskSnapshotTimer->start();

		// 应该放到初始化完成之后，不然数据会走想onMessage,参考股票版setMessageListener[8/3/2020 liujl5]
		_consumer->setMessageListener(this);
		return true;
	}
	else
	{
		endResetModel();
		return false;
	}
}

void RiskSourceModel::rebuildRiskTree()
{
	beginResetModel();
	_data->deleteAllChilds();
	_isDataInitialized = false; 

	auto instrumentData = InstrumentDataModel::getInstance().data();
	QVector<std::shared_ptr<InstrumentData>> instruments;
	QVector<std::shared_ptr<InstrumentData>> instrumentRespondings;
	QMap<std::shared_ptr<InstrumentData>, QVector<std::shared_ptr<InstrumentData>>> optionsMap;

	QMap<ExchangeId, QMap<QString, QVector<QDate>>>  continues;
	for (const auto &instrument : instrumentData) {
		if (instrument->instrumentType == InstrumentType::Options)
		{
			if (!continues[instrument->exchangeId].contains(instrument->underlyingId))
			{
				continues[instrument->exchangeId][instrument->underlyingId]
					= InstrumentDataModel::getInstance().getContinuousExpiryDateForUnderlying(
						instrument->exchangeId,instrument->underlyingId);
			}

			if (continues[instrument->exchangeId][instrument->underlyingId].contains(instrument->expiryDate))
			{
				// 连续报价
				std::shared_ptr<InstrumentData> base = instrument->pBaseInstrument.lock();
				if (base != Q_NULLPTR)
				{
					optionsMap[base].push_back(instrument);
					if (!instruments.contains(base))
					{
						instruments.push_back(base);
					}
				}
				else {
					instruments.push_back(instrument);
				}
			}
			else {
				// 非连续报价
				std::shared_ptr<InstrumentData> base = instrument->pBaseInstrument.lock();
				if (base != Q_NULLPTR)
				{ 
					if (!instrumentRespondings.contains(base))
					{
						instrumentRespondings.push_back(base);
					}
				}
				instrumentRespondings << instrument;
			}

		}
	}




	for (const auto &instrument : instrumentData) {
		if (instrument->instrumentType == InstrumentType::Options) {
			continue;
		}

		if (instruments.contains(instrument)
			|| instrumentRespondings.contains(instrument))
		{
			continue;
		}
		if (instrument->isResponding)
		{
			instrumentRespondings << instrument;
		}
		else {
			instruments.push_back(instrument);
		}
	} 

	auto &portfolioData = PortfolioDataModel::getInstance().data();
	for(auto &portfolio : portfolioData)
	{ 
		for (const auto &instrument : instruments)
		{
			if (instrument->instrumentType == InstrumentType::Consolidate) continue;
			RiskDataNew riskData;
			riskData.exchangeId = instrument->exchangeId;
			riskData.expiryDate = instrument->expiryDate;
			riskData.instrumentId = instrument->instrumentId;
			riskData.portfolioId = portfolio.portfolioId;
			riskData.underlyingId = instrument->underlyingId;
			riskData.type = RiskDataNew::Type::INSTRUMENT;
			_riskDataMap[riskData.instrumentId][riskData.portfolioId] = riskData;

			if (_pnlAdjustMap.contains(instrument->instrumentId))
			{
				auto adjustment = _pnlAdjustMap[riskData.instrumentId];
				/*riskData.marketPositionPnl += adjustment;
				riskData.marketTradingPnl += adjustment;
				riskData.theoreticalPositionPnl += adjustment;*/
				riskData.theoreticalTradingPnl += adjustment;
			}

			auto root = _data;
			TreeItem<RiskDataNew>* portfolioNode = nullptr;
			for(auto child : root->_childItems)
			{
				if (child->data().portfolioId == riskData.portfolioId)
				{
					portfolioNode = child;
					break;
				}
			}
			if (portfolioNode == nullptr)
			{
				RiskDataNew data;
				data.portfolioId = riskData.portfolioId;
				data.type = RiskDataNew::Type::PORTFOLIO;
				portfolioNode = new TreeItem<RiskDataNew>(data, root);
				root->appendChild(portfolioNode);
			}

			TreeItem<RiskDataNew>* exchangeNode = nullptr;
			for(auto child : portfolioNode->_childItems)
			{
				if (child->data().exchangeId == riskData.exchangeId)
				{
					exchangeNode = child;
					break;
				}
			}
			if (exchangeNode == nullptr)
			{
				RiskDataNew data;
				data.portfolioId = riskData.portfolioId;
				data.exchangeId = riskData.exchangeId;
				data.type = RiskDataNew::Type::EXCHANGE;
				exchangeNode = new TreeItem<RiskDataNew>(data, portfolioNode);
				portfolioNode->appendChild(exchangeNode);
			}

			TreeItem<RiskDataNew>* underlyingNode = nullptr;
			for(auto child : exchangeNode->_childItems)
			{
				if (child->data().underlyingId == riskData.underlyingId)
				{
					underlyingNode = child;
					break;
				}
			}
			if (underlyingNode == nullptr)
			{
				RiskDataNew data;
				data.portfolioId = riskData.portfolioId;
				data.exchangeId = riskData.exchangeId;
				data.underlyingId = riskData.underlyingId;
				data.type = RiskDataNew::Type::UNDERLYING;
				underlyingNode = new TreeItem<RiskDataNew>(data, exchangeNode);
				exchangeNode->appendChild(underlyingNode);
			}

			TreeItem<RiskDataNew>* expiryNode = nullptr;
			for (auto child : underlyingNode->_childItems)
			{
				if (child->data().expiryDate == riskData.expiryDate)
				{
					if (child->data().type == RiskDataNew::Type::EXPIRY)
					{
						expiryNode = child;
						break;
					}
				}
			}
			if (expiryNode == nullptr)
			{
				RiskDataNew data;
				data.portfolioId = riskData.portfolioId;
				data.exchangeId = riskData.exchangeId;
				data.underlyingId = riskData.underlyingId;
				data.expiryDate = riskData.expiryDate;
				switch (instrument->instrumentType)
				{
				case InstrumentType::ETF:
				case InstrumentType::Stock:
				case InstrumentType::Index:
					data = riskData;
					expiryNode = new TreeItem<RiskDataNew>(data, underlyingNode);
					underlyingNode->appendChild(expiryNode);
					continue;
				case InstrumentType::Options:
				case InstrumentType::Futures:
				case InstrumentType::EFP:
					data.type = RiskDataNew::Type::EXPIRY;
					expiryNode = new TreeItem<RiskDataNew>(data, underlyingNode);
					underlyingNode->appendChild(expiryNode);
					break;
				}
			}
			RiskDataNew data;
			data = riskData;
			auto instrumentNode = new TreeItem<RiskDataNew>(data, expiryNode);
			expiryNode->appendChild(instrumentNode);


			if (optionsMap.contains(instrument))
			{
				// 期货下挂期权列表
				for (const auto & option : optionsMap[instrument])
				{
					RiskDataNew riskData;
					riskData.exchangeId = option->exchangeId;
					riskData.expiryDate = option->expiryDate;
					riskData.instrumentId = option->instrumentId;
					riskData.portfolioId = portfolio.portfolioId;
					riskData.underlyingId = option->underlyingId;
					riskData.type = RiskDataNew::Type::INSTRUMENT;
					_riskDataMap[riskData.instrumentId][riskData.portfolioId] = riskData;
					auto optionNode = new TreeItem<RiskDataNew>(riskData, instrumentNode);
					instrumentNode->appendChild(optionNode); 
				}
			} 

		}
	}

	if (!instrumentRespondings.isEmpty())
	{ 
		for (auto &portfolio : portfolioData)
		{
			for (const auto &instrument : instrumentRespondings)
			{
				if (instrument->instrumentType == InstrumentType::Consolidate) continue;
				RiskDataNew riskData;
				riskData.exchangeId = instrument->exchangeId;
				riskData.expiryDate = instrument->expiryDate;
				riskData.instrumentId = instrument->instrumentId;
				riskData.portfolioId = portfolio.portfolioId;
				riskData.underlyingId = instrument->underlyingId;
				riskData.type = RiskDataNew::Type::INSTRUMENT;
				_riskDataMap[riskData.instrumentId][riskData.portfolioId] = riskData;

				if (_pnlAdjustMap.contains(instrument->instrumentId))
				{
					auto adjustment = _pnlAdjustMap[riskData.instrumentId];
					/*riskData.marketPositionPnl += adjustment;
					riskData.marketTradingPnl += adjustment;
					riskData.theoreticalPositionPnl += adjustment;*/
					riskData.theoreticalTradingPnl += adjustment;
				}

				auto root = _data;
				TreeItem<RiskDataNew>* portfolioNode = nullptr;
				for (auto child : root->_childItems)
				{
					if (child->data().portfolioId == riskData.portfolioId)
					{
						portfolioNode = child;
						break;
					}
				}
				if (portfolioNode == nullptr)
				{
					RiskDataNew data;
					data.portfolioId = riskData.portfolioId;
					data.type = RiskDataNew::Type::PORTFOLIO;
					portfolioNode = new TreeItem<RiskDataNew>(data, root);
					root->appendChild(portfolioNode);
				}

				TreeItem<RiskDataNew>* exchangeNode = nullptr;
				for (auto child : portfolioNode->_childItems)
				{
					if (child->data().exchangeId == riskData.exchangeId)
					{
						exchangeNode = child;
						break;
					}
				}
				if (exchangeNode == nullptr)
				{
					RiskDataNew data;
					data.portfolioId = riskData.portfolioId;
					data.exchangeId = riskData.exchangeId;
					data.type = RiskDataNew::Type::EXCHANGE;
					exchangeNode = new TreeItem<RiskDataNew>(data, portfolioNode);
					portfolioNode->appendChild(exchangeNode);
				}

				TreeItem<RiskDataNew>* underlyingNode = nullptr;
				for (auto child : exchangeNode->_childItems)
				{
					if (child->data().underlyingId == riskData.underlyingId)
					{
						underlyingNode = child;
						break;
					}
				}
				if (underlyingNode == nullptr)
				{
					RiskDataNew data;
					data.portfolioId = riskData.portfolioId;
					data.exchangeId = riskData.exchangeId;
					data.underlyingId = riskData.underlyingId;
					data.type = RiskDataNew::Type::UNDERLYING;
					underlyingNode = new TreeItem<RiskDataNew>(data, exchangeNode);
					exchangeNode->appendChild(underlyingNode);
				}

				TreeItem<RiskDataNew>* respondingsNode = nullptr;
				for (auto child : underlyingNode->_childItems)
				{
					if (child->data().type == RiskDataNew::Type::RESPONDINGS)
					{
						respondingsNode = child;
						break;
					}
				}

				if (respondingsNode == nullptr) {
					RiskDataNew respondings;
					respondings.type = RiskDataNew::Type::RESPONDINGS;
					respondingsNode = new TreeItem<RiskDataNew>(respondings, underlyingNode);
					underlyingNode->appendChild(respondingsNode);
				}



				TreeItem<RiskDataNew>* expiryNode = nullptr;
				for (auto child : respondingsNode->_childItems)
				{
					if (child->data().expiryDate == riskData.expiryDate)
					{
						if (child->data().type == RiskDataNew::Type::EXPIRY)
						{
							expiryNode = child;
							break;
						}
					}
				}
				if (expiryNode == nullptr)
				{
					RiskDataNew data;
					data.portfolioId = riskData.portfolioId;
					data.exchangeId = riskData.exchangeId;
					data.underlyingId = riskData.underlyingId;
					data.expiryDate = riskData.expiryDate;
					switch (instrument->instrumentType)
					{
					case InstrumentType::ETF:
					case InstrumentType::Stock:
					case InstrumentType::Index:
						data = riskData;
						expiryNode = new TreeItem<RiskDataNew>(data, respondingsNode);
						respondingsNode->appendChild(expiryNode);
						continue;
					case InstrumentType::Options:
					case InstrumentType::Futures:
					case InstrumentType::EFP:
						data.type = RiskDataNew::Type::EXPIRY;
						expiryNode = new TreeItem<RiskDataNew>(data, respondingsNode);
						respondingsNode->appendChild(expiryNode);
						break;
					}
				}
				RiskDataNew data;
				data = riskData;
				auto instrumentNode = new TreeItem<RiskDataNew>(data, expiryNode);
				expiryNode->appendChild(instrumentNode);  
			}
		}

	}
	std::function<void(TreeItem<RiskDataNew>*)> sortChild;
	sortChild = [&sortChild](TreeItem<RiskDataNew> *node)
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

void RiskSourceModel::onDataGet(const RiskDataNew& newRiskData_)
{
	auto instrument = InstrumentDataModel::getInstance().getInstrumentById(newRiskData_.instrumentId);
	if (instrument == nullptr)
		return;
	else if (instrument->instrumentType == InstrumentType::Consolidate)
		return;
	auto riskData = newRiskData_;
	riskData.underlyingId = instrument->underlyingId;
	riskData.expiryDate = instrument->expiryDate;
	_riskDataMap[riskData.instrumentId][riskData.portfolioId] = riskData;

	auto root = _data;  
	TreeItem<RiskDataNew>* portfolioNode = nullptr;
	for(auto child : root->_childItems)
	{
		if (child->data().portfolioId == riskData.portfolioId)
		{
			portfolioNode = child;
			break;
		}
	}
	if (portfolioNode == nullptr)
	{
		return;
	}

	TreeItem<RiskDataNew>* exchangeNode = nullptr;
	for(auto child : portfolioNode->_childItems)
	{
		if (child->data().exchangeId == riskData.exchangeId)
		{
			exchangeNode = child;
			break;
		}
	}
	if (exchangeNode == nullptr)
	{
		return;
	}

	TreeItem<RiskDataNew>* underlyingNode = nullptr;
	for(auto child : exchangeNode->_childItems)
	{
		if (child->data().underlyingId == riskData.underlyingId)
		{
			underlyingNode = child;
			break;
		}
	}
	if (underlyingNode == nullptr)
	{
		return;
	}

	TreeItem<RiskDataNew>* expiryNode = nullptr;
	for(auto child : underlyingNode->_childItems)
	{
		if (child->data().expiryDate == riskData.expiryDate && child->data().type == RiskDataNew::Type::EXPIRY)
		{
			expiryNode = child;
			break;
		}
		else if (child->data().instrumentId == riskData.instrumentId && child->data().type == RiskDataNew::Type::INSTRUMENT)
		{
			if (_pnlAdjustMap.contains(riskData.instrumentId))
			{
				auto adjustment = _pnlAdjustMap[riskData.instrumentId];
				/*riskData.marketPositionPnl += adjustment;
				riskData.marketTradingPnl += adjustment;
				riskData.theoreticalPositionPnl += adjustment;*/
				riskData.theoreticalTradingPnl += adjustment;
			}
			child->setData(riskData);
			//dataChanged(child->startIndex(), child->endIndex());
			TreeItem<RiskDataNew>* parent = child;

			// setData需要告知其他[3/16/2020 liujl5]
			emit newDataGot();
			return;
		}else if (child->data().type == RiskDataNew::Type::RESPONDINGS)
		{ 
			for (auto child1 : child->_childItems)
			{
				if (child1->data().expiryDate == riskData.expiryDate && child1->data().type == RiskDataNew::Type::EXPIRY)
				{
					expiryNode = child1;
					break;
				}
				else if (child1->data().instrumentId == riskData.instrumentId && child1->data().type == RiskDataNew::Type::INSTRUMENT)
				{
					if (_pnlAdjustMap.contains(riskData.instrumentId))
					{
						auto adjustment = _pnlAdjustMap[riskData.instrumentId];
						/*riskData.marketPositionPnl += adjustment;
						riskData.marketTradingPnl += adjustment;
						riskData.theoreticalPositionPnl += adjustment;*/
						riskData.theoreticalTradingPnl += adjustment;
					}
					child1->setData(riskData);
					//dataChanged(child->startIndex(), child->endIndex());
					TreeItem<RiskDataNew>* parent = child1;

					// setData需要告知其他[3/16/2020 liujl5]
					emit newDataGot();
					return;
				} 
			}
			if (expiryNode != nullptr)
			{
				break;
			}
		}
	}
	if (expiryNode == nullptr)
	{
		std::shared_ptr<InstrumentData> base = instrument->pBaseInstrument.lock();
		if (base != Q_NULLPTR)
		{
			QDate date = base->expiryDate;
			for (auto child : underlyingNode->_childItems)
			{
				if (child->data().expiryDate == date && child->data().type == RiskDataNew::Type::EXPIRY)
				{
					expiryNode = child;
					break;
				}
			}
		}
		if (expiryNode == nullptr)
		{
			return;
		}
	} 




	for(auto child : expiryNode->_childItems)
	{
		if (child->data().instrumentId == riskData.instrumentId)
		{
			if (_pnlAdjustMap.contains(riskData.instrumentId))
			{
				auto adjustment = _pnlAdjustMap[riskData.instrumentId];
				/*riskData.marketPositionPnl += adjustment;
				riskData.marketTradingPnl += adjustment;
				riskData.theoreticalPositionPnl += adjustment;*/
				riskData.theoreticalTradingPnl += adjustment;
			}
			child->setData(riskData);
			//dataChanged(child->startIndex(), child->endIndex());
			break;
		}

		if (!child->_childItems.isEmpty())
		{
			bool find = false;
			for (auto child1 : child->_childItems)
			{
				if (child1->data().instrumentId == riskData.instrumentId)
				{
					if (_pnlAdjustMap.contains(riskData.instrumentId))
					{
						auto adjustment = _pnlAdjustMap[riskData.instrumentId]; 
						riskData.theoreticalTradingPnl += adjustment;
					}
					child1->setData(riskData);
					find = true;
					break;
				} 
			}
			if (find)
			{
				break;
			}

		}

	}

	emit newDataGot();
}

void RiskSourceModel::updateData()
{ 
	//  [8/3/2020 liujl5]
// 	unique_ptr<Message> message(_consumer->receiveNoWait());
// 	while (message)
// 	{
// 		onMessage(message.get());
// 		message.reset(_consumer->receiveNoWait());
// 	}

	if (chrono::steady_clock::now() - _lastUpdateTime > 1s)
	{
		std::function<void(TreeItem<RiskDataNew>*)> updateData;
		updateData = [this, &updateData](TreeItem<RiskDataNew>* parent)
		{
			for (auto child : parent->_childItems)
			{
				updateData(child);
			}
			parent->updateData();
		};
		updateData(_data);
		emit dataChanged(QModelIndex(), QModelIndex(), { Qt::DisplayRole });
		_lastUpdateTime = chrono::steady_clock::now();
	}
}

template<>
void TreeItem<RiskDataNew>::childSort()
{
	auto lessThan = [](TreeItem<RiskDataNew> *left, TreeItem<RiskDataNew> *right)
	{
		if (left->data().type != right->data().type)
			return left->data().type < right->data().type;
		switch (left->data().type)
		{
		case RiskDataNew::Type::EXCHANGE:
			return left->data().exchangeId < right->data().exchangeId;
		case RiskDataNew::Type::UNDERLYING:
			return left->data().underlyingId < right->data().underlyingId;
		case RiskDataNew::Type::EXPIRY:
			return left->data().expiryDate < right->data().expiryDate;
		case RiskDataNew::Type::INSTRUMENT:
			return left->data().instrumentId < right->data().instrumentId;
		//  [7/1/2020 liujl5] 
		case RiskDataNew::Type::PORTFOLIO:
			return left->data().portfolioId < right->data().portfolioId;
		default:
			return false;
		}
		return false;
	};
	qSort(_childItems.begin(), _childItems.end(), lessThan);
}

void RiskSourceModel::setupMQSession()
{
	auto settings = new QSettings(CONFIG_FILE_PATH, QSettings::IniFormat);
	_session = MessageService::getInstance().createSession(Session::AUTO_ACKNOWLEDGE);
	_destinationC2S.reset(_session->createQueue(settings->value("MessageService/client_side_demand").toString().toStdString()));
	_destinationS2C.reset(_session->createTopic(settings->value("MessageService/server_side_publish").toString().toStdString()));
	_consumer.reset(_session->createConsumer(_destinationS2C.get(), QString("Group=%1").arg((int)MessageGroup::RISK).toStdString()));
	_producer.reset(_session->createProducer(_destinationC2S.get()));
	_producer->setDeliveryMode(DeliveryMode::NON_PERSISTENT); 
}

RiskDataNew RiskSourceModel::parseMessage(cms::MapMessage const* message_)
{
	RiskDataNew riskData;
	riskData.type = RiskDataNew::Type::INSTRUMENT;
	riskData.exchangeId = static_cast<ExchangeId>(message_->getByte("exid"));
	riskData.instrumentId = QString::fromStdString(message_->getString("inid"));
	riskData.portfolioId = message_->getInt("poid");
	riskData.longPosition = message_->getInt("lpos");
	riskData.shortPosition = message_->getInt("spos");
	riskData.skewCashDelta = message_->getDouble("scdt");
	riskData.skewCashGamma = message_->getDouble("scgm");
	riskData.vega = message_->getDouble("vega");
	riskData.theta = message_->getDouble("thet");
	//riskData.slope = message_->getDouble("slope");
	//riskData.marketPositionPnl = message_->getDouble("marketpositionpnl");
	//riskData.marketTradingPnl = message_->getDouble("markettradingpnl");
	//riskData.theoreticalPositionPnl = message_->getDouble("theoreticalpositionpnl");
	riskData.theoreticalTradingPnl = message_->getDouble("thtp");
	//riskData.theoreticalVolatility = message_->getDouble("theoreticalvolatility");
	//riskData.theoreticalPrice = message_->getDouble("theoreticalprice");
	//riskData.theoreticalBasePrice = message_->getDouble("theoreticalbaseprice");
	riskData.theoreticalBeforeResetPositionPnL = message_->getDouble("thrb");
	riskData.theoreticalAfterResetTradingPnL = message_->getDouble("thra");

	return riskData;
}

void RiskSourceModel::onRiskMatrixGet(const QMap<QString, vector<int>>& mapMatrixs) {
	if (mapMatrixs.empty()) {
		return;
	}
	for (auto const& key : mapMatrixs.keys())
	{
		_riskMatrixMap[key] = mapMatrixs.value(key);
	}
	emit riskMatrixRefreshed();
}

void RiskSourceModel::onRiskMatrixGetOld(cms::MapMessage const* message_)
{
	for (auto const& key : message_->getMapNames())
	{
		if (key.substr(0, 4) == "rkmx")
		{
			vector<int> newMatrix;
			splitBytes(message_->getBytes(key), newMatrix);
			if (newMatrix.size() == SChangeList.size() * volChangeList.size())
			{
				auto underlyingId = key.substr(5);
				_riskMatrixMap[QString::fromStdString(underlyingId)] = newMatrix;
			}
		}
	}
	emit riskMatrixRefreshed();
}

void RiskSourceModel::onRiskMatrixDetailGet( const QString& underlying
	, int SChangePercent, int volChangePercent, const QString& detail) {  

	QString detailKey = getRiskMatrixDetailMapKey(underlying, SChangePercent, volChangePercent); 
	auto& detailMap = _riskMatrixDetailMap[detailKey];
	detailMap.clear();
	for (auto item : detail.split(";"))
	{
		auto itemList = item.split("~");
		if (itemList.size() > 1)
		{
			auto instrumentId = itemList[0];
			bool successFlag;
			int pnlChangeInt = itemList[1].toInt(&successFlag);
			if (successFlag)
			{
				detailMap[instrumentId] = pnlChangeInt;
			}
		}
	}
	emit riskMatrixDetailRefreshed(underlying, SChangePercent, volChangePercent);
}
void RiskSourceModel::onRiskMatrixDetailGetOld(cms::MapMessage const* message_)
{
	QString underlying = QString::fromStdString(message_->getString("underlying"));
	int SChangePercent = message_->getInt("Schg");
	int volChangePercent = message_->getInt("volchg");
	QString detailKey = getRiskMatrixDetailMapKey(underlying, SChangePercent, volChangePercent);
	QString detail = QString::fromStdString(message_->getString("detail"));
	auto& detailMap = _riskMatrixDetailMap[detailKey];
	detailMap.clear();
	for (auto item : detail.split(";"))
	{
		auto itemList = item.split("~");
		if (itemList.size() > 1)
		{
			auto instrumentId = itemList[0];
			bool successFlag;
			int pnlChangeInt = itemList[1].toInt(&successFlag);
			if (successFlag)
			{
				detailMap[instrumentId] = pnlChangeInt;
			}
		}
	}
	emit riskMatrixDetailRefreshed(underlying, SChangePercent, volChangePercent);
}

QString RiskSourceModel::getRiskMatrixDetailMapKey(QString underlying_, int SChangePercent_, int volChangePercent_)
{
	return underlying_ + "-" + QString::number(SChangePercent_) + "-" + QString::number(volChangePercent_);
}

void RiskSourceModel::onMessage(cms::Message const* message_)
{
	auto mapMessage = dynamic_cast<MapMessage const*>(message_);
	MessageType type = (MessageType)mapMessage->getByteProperty("Type");

	//  [8/3/2020 liujl5]
// 	switch (type)
// 	{
// 	case PUBLISH_RISK:
// 		onDataGet(parseMessage(mapMessage));
// 		break;
// 	case PUBLISH_RISK_MATRIX:
// 		onRiskMatrixGet(mapMessage);
// 		break;
// 	case PUBLISH_RISK_MATRIX_DETAIL:
// 		onRiskMatrixDetailGet(mapMessage);
// 		break;
// 	default:
// 		break;
// 	}
	switch (type)
	{
	case PUBLISH_RISK:
		emit dataGot(parseMessage(mapMessage));
		break;
	case PUBLISH_RISK_MATRIX:
		{ 
			QMap<QString, vector<int>> mapMatrixs;
			for (auto const& key : mapMessage->getMapNames())
			{
				if (key.substr(0, 4) == "rkmx")
				{
					vector<int> newMatrix;
					splitBytes(mapMessage->getBytes(key), newMatrix);
					if (newMatrix.size() == SChangeList.size() * volChangeList.size())
					{
						auto underlyingId = key.substr(5);
						mapMatrixs[QString::fromStdString(underlyingId)] = newMatrix;
					}
				}
			}
			emit dataRiskMatrixGot(mapMatrixs);
		}
		break;
	case PUBLISH_RISK_MATRIX_DETAIL:
		{
			QString underlying = QString::fromStdString(mapMessage->getString("underlying"));
			int SChangePercent = mapMessage->getInt("Schg");
			int volChangePercent = mapMessage->getInt("volchg");
			QString detail = QString::fromStdString(mapMessage->getString("detail"));
			emit dataRiskMatrixDetailGot(underlying, SChangePercent, volChangePercent, detail);
		}
		break;
	default:
		break;
	}

 
}

void RiskSourceModel::setTextColorByColumn(int column_, QColor color_)
{
	_columnColor[column_].first = color_;
	emit dataChanged(index(0, column_), index(rowCount() - 1, column_), { Qt::TextColorRole });
	QSettings settings(CONFIG_FILE_PATH, QSettings::IniFormat);
	settings.beginWriteArray("RiskDataModel/colors");
	settings.setArrayIndex(column_);
	settings.setValue("text", color_);
	settings.endArray();
}

void RiskSourceModel::setBackgroundColorByColumn(int column_, QColor color_)
{
	_columnColor[column_].second = color_;
	emit dataChanged(index(0, column_), index(rowCount() - 1, column_), { Qt::BackgroundColorRole });
	QSettings settings(CONFIG_FILE_PATH, QSettings::IniFormat);
	settings.beginWriteArray("RiskDataModel/colors");
	settings.setArrayIndex(column_);
	settings.setValue("background", color_);
	settings.endArray();
}

inline
QColor RiskSourceModel::getTextColorByColumn(int column_) const
{
	return _columnColor[column_].first;
}

inline
QColor RiskSourceModel::getBackgroundColorByColumn(int column_) const
{
	return _columnColor[column_].second;
}

void RiskSourceModel::initializeColor()
{
	QSettings settings(CONFIG_FILE_PATH, QSettings::IniFormat);
	int size = settings.beginReadArray("RiskDataModel/colors");
	for (int i = 0; i < columnCount(); ++i)
	{
		settings.setArrayIndex(i);
		QColor textColor = settings.value("text", QColor(Qt::black)).value<QColor>();
		QColor backgroundColor = settings.value("background", QColor(240, 240, 240)).value<QColor>();
		_columnColor.push_back({ textColor, backgroundColor });
	}
	settings.endArray();
}

void RiskSourceModel::updatePositions(const QString& positions_)
{
	unique_ptr<MapMessage> message(_session->createMapMessage());
	message->setByteProperty("Group", static_cast<int>(MessageGroup::RISK));
	message->setByteProperty("Type", UPDATE_POSITION);
	message->setString("updatepositions", positions_.toStdString());
	_producer->send(message.get());
}

void RiskSourceModel::adjustPortfolio(int originPortfolioId_, int targetPortfolioId_, QString& adjustData_)
{
	unique_ptr<MapMessage> message(_session->createMapMessage());
	message->setByteProperty("Group", static_cast<int>(MessageGroup::RISK));
	message->setByteProperty("Type", ADJUST_PORTFOLIO);
	message->setInt("origin", originPortfolioId_);
	message->setInt("target", targetPortfolioId_);
	message->setString("adjustportfolio", adjustData_.toStdString());
	_producer->send(message.get());
}

void RiskSourceModel::resetPnL()
{
	unique_ptr<MapMessage> message(_session->createMapMessage());
	message->setByteProperty("Group", static_cast<int>(MessageGroup::RISK));
	message->setByteProperty("Type", RESET_PNL);
	_producer->send(message.get());
}

double RiskSourceModel::getInstrumentPnlAdjustment(QString instrumentId_)
{
	if (_pnlAdjustMap.contains(instrumentId_))
	{
		return _pnlAdjustMap[instrumentId_];
	}
	else
	{
		return 0.0;
	}
}

void RiskSourceModel::setInstrumentPnlAdjustment(QString instrumentId_, double adjustment_)
{
	_pnlAdjustMap[instrumentId_] = adjustment_;

	QSettings riskAdjustments(CONFIG_FILE_PATH, QSettings::IniFormat);
	riskAdjustments.beginGroup("RiskAdjustment");
	riskAdjustments.remove("");
	for (auto key : _pnlAdjustMap.keys())
	{
		if (_pnlAdjustMap[key] != 0.0)
		{
			riskAdjustments.setValue(key, _pnlAdjustMap[key]);
		}
	}
	riskAdjustments.endGroup();
}

void RiskSourceModel::queryRiskMatrix()
{
	unique_ptr<MapMessage> message(_session->createMapMessage());
	message->setByteProperty("Group", static_cast<int>(MessageGroup::RISK));
	message->setByteProperty("Type", QUERY_RISK_MATRIX);
	unique_ptr<TemporaryQueue> tmpQueue(_session->createTemporaryQueue());
	unique_ptr<MessageConsumer> tmpConsumer(_session->createConsumer(tmpQueue.get()));
	message->setCMSReplyTo(tmpQueue.get());
	_producer->send(message.get());
}

void RiskSourceModel::queryRiskMatrixDetail(QString underlying_, int SChangePercent_, int volChangePercent_)
{
	unique_ptr<MapMessage> message(_session->createMapMessage());
	message->setByteProperty("Group", static_cast<int>(MessageGroup::RISK));
	message->setByteProperty("Type", QUERY_RISK_MATRIX_DETAIL);
	message->setString("underlying", underlying_.toStdString());
	message->setInt("Schg", SChangePercent_);
	message->setInt("volchg", volChangePercent_);
	unique_ptr<TemporaryQueue> tmpQueue(_session->createTemporaryQueue());
	unique_ptr<MessageConsumer> tmpConsumer(_session->createConsumer(tmpQueue.get()));
	message->setCMSReplyTo(tmpQueue.get());
	_producer->send(message.get());
}

QString RiskSourceModel::getLog()
{
	QString log = "";
	auto title = LOG_DATA_DELIMINATOR
		+ getFixLengthString("ID", 15, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
		+ getFixLengthString("NetPos", 8, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
		+ getFixLengthString("LongPos", 8, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
		+ getFixLengthString("ShortPos", 8, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
		+ getFixLengthString("CashDelta", 12, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
		+ getFixLengthString("CashGamma", 12, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
		+ getFixLengthString("Vega", 12, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
		+ getFixLengthString("Theta", 12, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
		+ getFixLengthString("DayT(th)", 12, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
		+ getFixLengthString("RstPChg.(th)", 12, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
		+ getFixLengthString("ResetT(th)", 12, Qt::AlignCenter) + LOG_DATA_DELIMINATOR;
	auto delimeter = getRepeatString('-', title.toLocal8Bit().length());

	log += getFixLengthString("风险统计", title.toLocal8Bit().length(), Qt::AlignCenter) + "\n";
	log += delimeter + "\n" + title + "\n" + delimeter + "\n";

	auto root = _data;
	for (auto portfolioNode : root->_childItems)
	{
		log += portfolioNode->data().getLog() + "\n";
		for (auto exchangeNode : portfolioNode->_childItems)
		{
			log += exchangeNode->data().getLog() + "\n";
			for (auto underlyingNode : exchangeNode->_childItems)
			{
				log += underlyingNode->data().getLog() + "\n";
				for (auto expiryNode : underlyingNode->_childItems)
				{
					log += expiryNode->data().getLog() + "\n";
					for (auto instrumentNode : expiryNode->_childItems)
					{
						log += instrumentNode->data().getLog() + "\n";
					}
				}
			}
		}
	}

	log += delimeter + "\n";

	return log;
}

void RiskSourceModel::saveData()
{
	QTime currTime = QDateTime::currentDateTime().time();
	bool futureTradingFlag = true;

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
		|| (currTime > QTime(15, 0) && currTime < QTime(21, 0)))
		futureTradingFlag = false;

	if (!futureTradingFlag)
	{
		return;
	}
	double time = futuresCurTime;
	auto& insModel = InstrumentDataModel::getInstance();
	auto root = _data;
	for (auto portfolioNode : root->_childItems)
	{
		auto portfolioId = portfolioNode->data().portfolioId;
		_portfolioTheoreticalTradingPnLSnapShotCache[portfolioId] += QPointF(time, portfolioNode->data().theoreticalTradingPnl);
		_portfolioTheoreticalPreResetPositionPnLSnapShotCache[portfolioId] += QPointF(time, portfolioNode->data().theoreticalBeforeResetPositionPnL);
		_portfolioTheoreticalProResetTradingPnLSnapShotCache[portfolioId] += QPointF(time, portfolioNode->data().theoreticalAfterResetTradingPnL);
		_portfolioDeltaSnapShotCache[portfolioId] += QPointF(time, portfolioNode->data().skewCashDelta);
		_portfolioVegaSnapShotCache[portfolioId] += QPointF(time, portfolioNode->data().vega);
		_portfolioGammaSnapShotCache[portfolioId] += QPointF(time, portfolioNode->data().skewCashGamma);

		for (auto exchangeNode : portfolioNode->_childItems)
		{
			auto exchangeId = exchangeNode->data().exchangeId;
			_exchangeTheoreticalTradingPnLSnapShotCache[portfolioId][exchangeId] += QPointF(time, exchangeNode->data().theoreticalTradingPnl);
			_exchangeTheoreticalPreResetPositionPnLSnapShotCache[portfolioId][exchangeId] += QPointF(time, exchangeNode->data().theoreticalBeforeResetPositionPnL);
			_exchangeTheoreticalProResetTradingPnLSnapShotCache[portfolioId][exchangeId] += QPointF(time, exchangeNode->data().theoreticalAfterResetTradingPnL);
			_exchangeDeltaSnapShotCache[portfolioId][exchangeId] += QPointF(time, exchangeNode->data().skewCashDelta);
			_exchangeVegaSnapShotCache[portfolioId][exchangeId] += QPointF(time, exchangeNode->data().vega);
			_exchangeGammaSnapShotCache[portfolioId][exchangeId] += QPointF(time, exchangeNode->data().skewCashGamma);

			for (auto underlyingNode : exchangeNode->_childItems)
			{
				auto underlying = underlyingNode->data().underlyingId;
				_underlyingTheoreticalTradingPnLSnapShotCache[portfolioId][exchangeId][underlying] += QPointF(time, underlyingNode->data().theoreticalTradingPnl);
				_underlyingTheoreticalPreResetPositionPnLSnapShotCache[portfolioId][exchangeId][underlying] += QPointF(time, underlyingNode->data().theoreticalBeforeResetPositionPnL);
				_underlyingTheoreticalProResetTradingPnLSnapShotCache[portfolioId][exchangeId][underlying] += QPointF(time, underlyingNode->data().theoreticalAfterResetTradingPnL);
				_underlyingDeltaSnapShotCache[portfolioId][exchangeId][underlying] += QPointF(time, underlyingNode->data().skewCashDelta);
				_underlyingVegaSnapShotCache[portfolioId][exchangeId][underlying] += QPointF(time, underlyingNode->data().vega);
				_underlyingGammaSnapShotCache[portfolioId][exchangeId][underlying] += QPointF(time, underlyingNode->data().skewCashGamma);

				for (auto expiryNode : underlyingNode->_childItems)
				{
					auto expiry = expiryNode->data().expiryDate.toString("yyyy-MM-dd");
					_expiryTheoreticalTradingPnLSnapShotCache[portfolioId][exchangeId][underlying][expiry] += QPointF(time, expiryNode->data().theoreticalTradingPnl);
					_expiryTheoreticalPreResetPositionPnLSnapShotCache[portfolioId][exchangeId][underlying][expiry] += QPointF(time, expiryNode->data().theoreticalBeforeResetPositionPnL);
					_expiryTheoreticalProResetTradingPnLSnapShotCache[portfolioId][exchangeId][underlying][expiry] += QPointF(time, expiryNode->data().theoreticalAfterResetTradingPnL);
					_expiryDeltaSnapShotCache[portfolioId][exchangeId][underlying][expiry] += QPointF(time, expiryNode->data().skewCashDelta);
					_expiryVegaSnapShotCache[portfolioId][exchangeId][underlying][expiry] += QPointF(time, expiryNode->data().vega);
					_expiryGammaSnapShotCache[portfolioId][exchangeId][underlying][expiry] += QPointF(time, expiryNode->data().skewCashGamma);

					for (auto instrumentNode : expiryNode->_childItems)
					{
						auto instrumentId = instrumentNode->data().instrumentId;
						auto ins = insModel.getInstrumentById(instrumentId);
						if (ins)
						{
							auto strike = OptionPricingUtilities::getX(*ins);
							_instrumentTheoreticalTradingPnLSnapShotCache[portfolioId][exchangeId][underlying][expiry][strike][ins->kind] += QPointF(time, instrumentNode->data().theoreticalTradingPnl);
							_instrumentTheoreticalPreResetPositionPnLSnapShotCache[portfolioId][exchangeId][underlying][expiry][strike][ins->kind] += QPointF(time, instrumentNode->data().theoreticalBeforeResetPositionPnL);
							_instrumentTheoreticalProResetTradingPnLSnapShotCache[portfolioId][exchangeId][underlying][expiry][strike][ins->kind] += QPointF(time, instrumentNode->data().theoreticalAfterResetTradingPnL);
							_instrumentDeltaSnapShotCache[portfolioId][exchangeId][underlying][expiry][strike][ins->kind] += QPointF(time, instrumentNode->data().skewCashDelta);
							_instrumentVegaSnapShotCache[portfolioId][exchangeId][underlying][expiry][strike][ins->kind] += QPointF(time, instrumentNode->data().vega);
							_instrumentGammaSnapShotCache[portfolioId][exchangeId][underlying][expiry][strike][ins->kind] += QPointF(time, instrumentNode->data().skewCashGamma);
						}
					}
				}
			}
		}
	}
}

QPolygonF RiskSourceModel::theoreticalTradingPnLSnapShot(RiskDataNew::Type riskType_, int portfolioId_, ExchangeId exchange_, QString underlying_, QString expiryString_, double strike_, CallPut callPut_)
{
	if (riskType_ == RiskDataNew::Type::PORTFOLIO)
	{
		return _portfolioTheoreticalTradingPnLSnapShotCache[portfolioId_];
	}
	else if (riskType_ == RiskDataNew::Type::EXCHANGE)
	{
		return _exchangeTheoreticalTradingPnLSnapShotCache[portfolioId_][exchange_];
	}
	else if (riskType_ == RiskDataNew::Type::UNDERLYING)
	{
		return _underlyingTheoreticalTradingPnLSnapShotCache[portfolioId_][exchange_][underlying_];
	}
	else if (riskType_ == RiskDataNew::Type::EXPIRY)
	{
		return _expiryTheoreticalTradingPnLSnapShotCache[portfolioId_][exchange_][underlying_][expiryString_];
	}
	else if (riskType_ == RiskDataNew::Type::INSTRUMENT)
	{
		return _instrumentTheoreticalTradingPnLSnapShotCache[portfolioId_][exchange_][underlying_][expiryString_][strike_][callPut_];
	}
	return QPolygonF();
}

QPolygonF RiskSourceModel::theoreticalPreResetPositionPnLSnapShot(RiskDataNew::Type riskType_, int portfolioId_, ExchangeId exchange_, QString underlying_, QString expiryString_, double strike_, CallPut callPut_)
{
	if (riskType_ == RiskDataNew::Type::PORTFOLIO)
	{
		return _portfolioTheoreticalPreResetPositionPnLSnapShotCache[portfolioId_];
	}
	else if (riskType_ == RiskDataNew::Type::EXCHANGE)
	{
		return _exchangeTheoreticalPreResetPositionPnLSnapShotCache[portfolioId_][exchange_];
	}
	else if (riskType_ == RiskDataNew::Type::UNDERLYING)
	{
		return _underlyingTheoreticalPreResetPositionPnLSnapShotCache[portfolioId_][exchange_][underlying_];
	}
	else if (riskType_ == RiskDataNew::Type::EXPIRY)
	{
		return _expiryTheoreticalPreResetPositionPnLSnapShotCache[portfolioId_][exchange_][underlying_][expiryString_];
	}
	else if (riskType_ == RiskDataNew::Type::INSTRUMENT)
	{
		return _instrumentTheoreticalPreResetPositionPnLSnapShotCache[portfolioId_][exchange_][underlying_][expiryString_][strike_][callPut_];
	}
	return QPolygonF();
}

QPolygonF RiskSourceModel::theoreticalProResetTradingPnLSnapShot(RiskDataNew::Type riskType_, int portfolioId_, ExchangeId exchange_, QString underlying_, QString expiryString_, double strike_, CallPut callPut_)
{
	if (riskType_ == RiskDataNew::Type::PORTFOLIO)
	{
		return _portfolioTheoreticalProResetTradingPnLSnapShotCache[portfolioId_];
	}
	else if (riskType_ == RiskDataNew::Type::EXCHANGE)
	{
		return _exchangeTheoreticalProResetTradingPnLSnapShotCache[portfolioId_][exchange_];
	}
	else if (riskType_ == RiskDataNew::Type::UNDERLYING)
	{
		return _underlyingTheoreticalProResetTradingPnLSnapShotCache[portfolioId_][exchange_][underlying_];
	}
	else if (riskType_ == RiskDataNew::Type::EXPIRY)
	{
		return _expiryTheoreticalProResetTradingPnLSnapShotCache[portfolioId_][exchange_][underlying_][expiryString_];
	}
	else if (riskType_ == RiskDataNew::Type::INSTRUMENT)
	{
		return _instrumentTheoreticalProResetTradingPnLSnapShotCache[portfolioId_][exchange_][underlying_][expiryString_][strike_][callPut_];
	}
	return QPolygonF();
}

QPolygonF RiskSourceModel::deltaSnapShot(RiskDataNew::Type riskType_, int portfolioId_, ExchangeId exchange_, QString underlying_, QString expiryString_, double strike_, CallPut callPut_)
{
	if (riskType_ == RiskDataNew::Type::PORTFOLIO)
	{
		return _portfolioDeltaSnapShotCache[portfolioId_];
	}
	else if (riskType_ == RiskDataNew::Type::EXCHANGE)
	{
		return _exchangeDeltaSnapShotCache[portfolioId_][exchange_];
	}
	else if (riskType_ == RiskDataNew::Type::UNDERLYING)
	{
		return _underlyingDeltaSnapShotCache[portfolioId_][exchange_][underlying_];
	}
	else if (riskType_ == RiskDataNew::Type::EXPIRY)
	{
		return _expiryDeltaSnapShotCache[portfolioId_][exchange_][underlying_][expiryString_];
	}
	else if (riskType_ == RiskDataNew::Type::INSTRUMENT)
	{
		return _instrumentDeltaSnapShotCache[portfolioId_][exchange_][underlying_][expiryString_][strike_][callPut_];
	}
	return QPolygonF();
}

QPolygonF RiskSourceModel::vegaSnapShot(RiskDataNew::Type riskType_, int portfolioId_, ExchangeId exchange_, QString underlying_, QString expiryString_, double strike_, CallPut callPut_)
{
	if (riskType_ == RiskDataNew::Type::PORTFOLIO)
	{
		return _portfolioVegaSnapShotCache[portfolioId_];
	}
	else if (riskType_ == RiskDataNew::Type::EXCHANGE)
	{
		return _exchangeVegaSnapShotCache[portfolioId_][exchange_];
	}
	else if (riskType_ == RiskDataNew::Type::UNDERLYING)
	{
		return _underlyingVegaSnapShotCache[portfolioId_][exchange_][underlying_];
	}
	else if (riskType_ == RiskDataNew::Type::EXPIRY)
	{
		return _expiryVegaSnapShotCache[portfolioId_][exchange_][underlying_][expiryString_];
	}
	else if (riskType_ == RiskDataNew::Type::INSTRUMENT)
	{
		return _instrumentVegaSnapShotCache[portfolioId_][exchange_][underlying_][expiryString_][strike_][callPut_];
	}
	return QPolygonF();
}

QPolygonF RiskSourceModel::gammaSnapShot(RiskDataNew::Type riskType_, int portfolioId_, ExchangeId exchange_, QString underlying_, QString expiryString_, double strike_, CallPut callPut_)
{
	if (riskType_ == RiskDataNew::Type::PORTFOLIO)
	{
		return _portfolioGammaSnapShotCache[portfolioId_];
	}
	else if (riskType_ == RiskDataNew::Type::EXCHANGE)
	{
		return _exchangeGammaSnapShotCache[portfolioId_][exchange_];
	}
	else if (riskType_ == RiskDataNew::Type::UNDERLYING)
	{
		return _underlyingGammaSnapShotCache[portfolioId_][exchange_][underlying_];
	}
	else if (riskType_ == RiskDataNew::Type::EXPIRY)
	{
		return _expiryGammaSnapShotCache[portfolioId_][exchange_][underlying_][expiryString_];
	}
	else if (riskType_ == RiskDataNew::Type::INSTRUMENT)
	{
		return _instrumentGammaSnapShotCache[portfolioId_][exchange_][underlying_][expiryString_][strike_][callPut_];
	}
	return QPolygonF();
}