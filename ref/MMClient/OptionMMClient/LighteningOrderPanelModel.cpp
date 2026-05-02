#include "LighteningOrderPanelModel.h"
#include "OrderDataModel.h"
#include "LighteningOrderPanel.h"
#include "StrategyDataModel.h"

using namespace std;

const QMap<LighteningOrderPanelColumnHeader, QString> LighteningOrderPanelModel::headerText
{
	{LighteningOrderPanelColumnHeader::BID_EXCHANGE_ORDER_VOLUME, "O.Bid#"},
	{LighteningOrderPanelColumnHeader::BID_MARKET_VOLUME, "Bid#"},
	{LighteningOrderPanelColumnHeader::PRICE, "price"},
	{LighteningOrderPanelColumnHeader::ASK_MARKET_VOLUME, "Ask#"},
	{LighteningOrderPanelColumnHeader::ASK_EXCHANGE_ORDER_VOLUME, "O.Ask#"},
};

LighteningOrderPanelModel::LighteningOrderPanelModel(QObject *parent) : QAbstractTableModel(parent)
{
	_refreshTimer = new QTimer(this);
	_refreshTimer->setInterval(50);
	connect(_refreshTimer, &QTimer::timeout, this, &LighteningOrderPanelModel::reset);
	_refreshTimer->start();
}

int LighteningOrderPanelModel::rowCount(const QModelIndex &parent) const
{
	return _data.size();
}

int LighteningOrderPanelModel::columnCount(const QModelIndex &parent) const
{
	return static_cast<int>(LighteningOrderPanelColumnHeader::Count);
}

QVariant LighteningOrderPanelModel::headerData(int section, Qt::Orientation orientation, int role) const
{
	if (orientation == Qt::Horizontal)
	{
		if (role == Qt::DisplayRole)
			return headerText[static_cast<LighteningOrderPanelColumnHeader>(section)];
	}
	return QVariant();
}

QVariant LighteningOrderPanelModel::data(const QModelIndex &index, int role) const
{
	auto column = static_cast<LighteningOrderPanelColumnHeader>(index.column());
	auto rowData = _data[index.row()];
	if (role == Qt::DisplayRole)
	{
		if (rowData->isValidPrice)
		{
			switch (column)
			{
			case LighteningOrderPanelColumnHeader::BID_EXCHANGE_ORDER_VOLUME:
				if (rowData->bidOwnVolume)
					return rowData->bidOwnVolume;
				break;
			case LighteningOrderPanelColumnHeader::BID_MARKET_VOLUME:
				if (rowData->bidMarketVolume)
					return rowData->bidMarketVolume;
				break;
			case LighteningOrderPanelColumnHeader::ASK_EXCHANGE_ORDER_VOLUME:
				if (rowData->askOwnVolume)
					return rowData->askOwnVolume;
				break;
			case LighteningOrderPanelColumnHeader::ASK_MARKET_VOLUME:
				if (rowData->askMarketVolume)
					return rowData->askMarketVolume;
				break;
			case LighteningOrderPanelColumnHeader::PRICE:
				if (rowData->isLastPrice)
					return "→" + QString::number((double)rowData->price / _pInstrument->minTickMultiplier, 'f', _pInstrument->numOfDigits);
				else
					return " " + QString::number((double)rowData->price / _pInstrument->minTickMultiplier, 'f', _pInstrument->numOfDigits);
				break;
			default:
				break;
			}
		}
	}
	else if (role == Qt::BackgroundColorRole)
	{
		QColor askColor = QColor(Qt::green);
		askColor.setAlpha(64);
		QColor bidColor = QColor(Qt::red);
		bidColor.setAlpha(64);
		if (rowData->area == OrderBookAreaType::BID)
			return bidColor;
		else if (rowData->area == OrderBookAreaType::ASK)
			return askColor;
	}
	else if (role == Qt::TextColorRole)
	{
		switch (column)
		{
		case LighteningOrderPanelColumnHeader::BID_EXCHANGE_ORDER_VOLUME:
			return QColor(Qt::red);
		case LighteningOrderPanelColumnHeader::ASK_EXCHANGE_ORDER_VOLUME:
			return QColor(Qt::darkGreen);
		case LighteningOrderPanelColumnHeader::BID_MARKET_VOLUME:
		case LighteningOrderPanelColumnHeader::ASK_MARKET_VOLUME:
			if (!rowData->isFreshPrice)
			{
				return QColor(Qt::darkGray);
			}
			break;
		default:
			break;
		}
	}
	else if (role == Qt::TextAlignmentRole)
	{
		return Qt::AlignRight;
	}
	else if (role == Qt::UserRole)
	{
		return QVariant::fromValue(rowData);
	}

	return QVariant();
}

void LighteningOrderPanelModel::setInstrument(std::shared_ptr<InstrumentData> pInstrument)
{
	_pInstrument = pInstrument;
	_isMidInitialized = false;
	_marketDataMap.clear();
	reset();
}

void LighteningOrderPanelModel::reset()
{
	beginResetModel();

	_data.clear();
	if (_pInstrument && (_pInstrument->marketAskVolume || _pInstrument->marketBidVolume || _pInstrument->lastPriceOnMarket > 0))
	{
		if (!_isMidInitialized || _isAutoMid)
		{
			if (_pInstrument->marketAskVolume && _pInstrument->marketBidVolume)
			{
				if (_pInstrument->marketAskPrice - _pInstrument->marketBidPrice == 1)
				{
					_midPrice = _pInstrument->marketAskPrice;
				}
				_midPrice = (_pInstrument->marketAskPrice + _pInstrument->marketBidPrice) / 2;
			}
			else if (_pInstrument->marketAskVolume)
			{
				_midPrice = _pInstrument->marketAskPrice;
			}
			else if (_pInstrument->marketBidVolume)
			{
				_midPrice = _pInstrument->marketBidPrice;
			}
			else if (_pInstrument->lastPriceOnMarket > 0)
			{
				_midPrice = _pInstrument->lastPriceOnMarket;
			}
			_midPrice = (int)(_midPrice / _pInstrument->mintick)*_pInstrument->mintick + 0.5;
			_isMidInitialized = true;
		}
		int numOfLines;
		if (_isWindowInitialized)
		{
			numOfLines = std::max<int>((LighteningOrderPanel::getInstance().getTableHeight() - 30) / 20, 1);
		}
		else
		{
			numOfLines = 10;
		}
		int priceBoxNum = _tickBoxNum * _pInstrument->mintick * _pInstrument->minTickMultiplier;
		int maxPrice = _midPrice + (numOfLines / 2 + numOfLines % 2) * priceBoxNum;
		int minPrice = _midPrice - numOfLines / 2 * priceBoxNum;

		int maxMarketPrice = std::numeric_limits<int>::min();
		int minMarketPrice = std::numeric_limits<int>::max();

		auto orders = OrderDataModel::getInstance().getUnfinishedOrders(_pInstrument->instrumentId);
		
		for (auto price = maxPrice; price >= minPrice; price -= priceBoxNum)
		{
			auto orderData = make_shared<LighteningOrderData>();
			orderData->price = price;

			if (_pInstrument->marketBidPrice >= price && _pInstrument->marketBidPrice < price + priceBoxNum)
			{
				orderData->bidMarketVolume += _pInstrument->marketBidVolume;
				if (_pInstrument->marketBidPrice > maxMarketPrice) maxMarketPrice = _pInstrument->marketBidPrice;
				if (_pInstrument->marketBidPrice < minMarketPrice) minMarketPrice = _pInstrument->marketBidPrice;
			}
			if (_pInstrument->marketBidPrice2 >= price && _pInstrument->marketBidPrice2 < price + priceBoxNum)
			{
				orderData->bidMarketVolume += _pInstrument->marketBidVolume2;
				if (_pInstrument->marketBidPrice2 > maxMarketPrice) maxMarketPrice = _pInstrument->marketBidPrice2;
				if (_pInstrument->marketBidPrice2 < minMarketPrice) minMarketPrice = _pInstrument->marketBidPrice2;
			}
			if (_pInstrument->marketBidPrice3 >= price && _pInstrument->marketBidPrice3 < price + priceBoxNum)
			{
				orderData->bidMarketVolume += _pInstrument->marketBidVolume3;
				if (_pInstrument->marketBidPrice3 > maxMarketPrice) maxMarketPrice = _pInstrument->marketBidPrice3;
				if (_pInstrument->marketBidPrice3 < minMarketPrice) minMarketPrice = _pInstrument->marketBidPrice3;
			}
			if (_pInstrument->marketBidPrice4 >= price && _pInstrument->marketBidPrice4 < price + priceBoxNum)
			{
				orderData->bidMarketVolume += _pInstrument->marketBidVolume4;
				if (_pInstrument->marketBidPrice4 > maxMarketPrice) maxMarketPrice = _pInstrument->marketBidPrice4;
				if (_pInstrument->marketBidPrice4 < minMarketPrice) minMarketPrice = _pInstrument->marketBidPrice4;
			}
			if (_pInstrument->marketBidPrice5 >= price && _pInstrument->marketBidPrice5 < price + priceBoxNum)
			{
				orderData->bidMarketVolume += _pInstrument->marketBidVolume5;
				if (_pInstrument->marketBidPrice5 > maxMarketPrice) maxMarketPrice = _pInstrument->marketBidPrice5;
				if (_pInstrument->marketBidPrice5 < minMarketPrice) minMarketPrice = _pInstrument->marketBidPrice5;
			}

			if (_pInstrument->marketAskPrice >= price && _pInstrument->marketAskPrice < price + priceBoxNum)
			{
				orderData->askMarketVolume += _pInstrument->marketAskVolume;
				if (_pInstrument->marketAskPrice > maxMarketPrice) maxMarketPrice = _pInstrument->marketAskPrice;
				if (_pInstrument->marketAskPrice < minMarketPrice) minMarketPrice = _pInstrument->marketAskPrice;
			}
			if (_pInstrument->marketAskPrice2 >= price && _pInstrument->marketAskPrice2 < price + priceBoxNum)
			{
				orderData->askMarketVolume += _pInstrument->marketAskVolume2;
				if (_pInstrument->marketAskPrice2 > maxMarketPrice) maxMarketPrice = _pInstrument->marketAskPrice2;
				if (_pInstrument->marketAskPrice2 < minMarketPrice) minMarketPrice = _pInstrument->marketAskPrice2;
			}
			if (_pInstrument->marketAskPrice3 >= price && _pInstrument->marketAskPrice3 < price + priceBoxNum)
			{
				orderData->askMarketVolume += _pInstrument->marketAskVolume3;
				if (_pInstrument->marketAskPrice3 > maxMarketPrice) maxMarketPrice = _pInstrument->marketAskPrice3;
				if (_pInstrument->marketAskPrice3 < minMarketPrice) minMarketPrice = _pInstrument->marketAskPrice3;
			}
			if (_pInstrument->marketAskPrice4 >= price && _pInstrument->marketAskPrice4 < price + priceBoxNum)
			{
				orderData->askMarketVolume += _pInstrument->marketAskVolume4;
				if (_pInstrument->marketAskPrice4 > maxMarketPrice) maxMarketPrice = _pInstrument->marketAskPrice4;
				if (_pInstrument->marketAskPrice4 < minMarketPrice) minMarketPrice = _pInstrument->marketAskPrice4;
			}
			if (_pInstrument->marketAskPrice5 >= price && _pInstrument->marketAskPrice5 < price + priceBoxNum)
			{
				orderData->askMarketVolume += _pInstrument->marketAskVolume5;
				if (_pInstrument->marketAskPrice5 > maxMarketPrice) maxMarketPrice = _pInstrument->marketAskPrice5;
				if (_pInstrument->marketAskPrice5 < minMarketPrice) minMarketPrice = _pInstrument->marketAskPrice5;
			}

			if (_pInstrument->marketBidVolume && price <= _pInstrument->marketBidPrice)
			{
				orderData->area = OrderBookAreaType::BID;
				orderData->askMarketVolume = 0;
			}
			else if (_pInstrument->marketAskVolume && price >= _pInstrument->marketAskPrice)
			{
				orderData->area = OrderBookAreaType::ASK;
				orderData->bidMarketVolume = 0;
			}

			for (auto pOrder : orders)
			{
				auto volume = pOrder->volumeTotal;
				if (pOrder->orderPrice >= price && pOrder->orderPrice < price + priceBoxNum && volume > 0)
				{
					if (pOrder->longShort == LongShort::LONG)
					{
						orderData->bidOwnVolume += volume;
					}
					else if (pOrder->longShort == LongShort::SHORT)
					{
						orderData->askOwnVolume += volume;
					}
				}
			}

			for (int i = 0; i < MAX_LEVEL; ++i)
			{
				auto pStrategy = StrategyDataModel::getInstance().getStrategyById(_pInstrument->strategyId[i]);
				if (pStrategy
					&& !(pStrategy->strategyTypeId == StrategyTypeId::FUTURE_MARKETMAKING_STRATEGY)
					&& !(pStrategy->strategyTypeId == StrategyTypeId::FLEXIBLE_HEDGE_FUTURE_MARKET_MAKING_STRATEGY)
					&& !(pStrategy->strategyTypeId == StrategyTypeId::ENHANCED_FUTURE_HEDGE_DETECT_QUOTING_ADJUST_STRATEGY && _pInstrument->instrumentType == InstrumentType::Futures))
				{
					auto bidStatus = _pInstrument->ownBidStatus[i];
					if (bidStatus == OrderStatus::EXCHANGE_ORDER
						|| bidStatus == OrderStatus::PARTIAL_FILLED
						|| bidStatus == OrderStatus::PENDING_DELETE)
					{
						auto volume = _pInstrument->ownBidVolume[i];
						if (_pInstrument->ownBidPrice[i] >= price
							&& _pInstrument->ownBidPrice[i] < price + priceBoxNum
							&& volume > 0)
						{
							orderData->bidOwnVolume += volume;
						}
					}
					auto askStatus = _pInstrument->ownAskStatus[i];
					if (askStatus == OrderStatus::EXCHANGE_ORDER
						|| askStatus == OrderStatus::PARTIAL_FILLED
						|| askStatus == OrderStatus::PENDING_DELETE)
					{
						auto volume = _pInstrument->ownAskVolume[i];
						if (_pInstrument->ownAskPrice[i] >= price
							&& _pInstrument->ownAskPrice[i] < price + priceBoxNum
							&& volume > 0)
						{
							orderData->askOwnVolume += volume;
						}
					}
				}
			}

			if (_pInstrument->lastPriceOnMarket >= price && _pInstrument->lastPriceOnMarket < price + priceBoxNum)
			{
				orderData->isLastPrice = true;
			}

			if (price <= _pInstrument->upperLimit && price >= _pInstrument->lowerLimit)
			{
				orderData->isValidPrice = true;
			}

			_data.push_back(orderData);
		}

		for (auto pOrderData : _data)
		{
			if (pOrderData->price <= maxMarketPrice && pOrderData->price >= minMarketPrice)
			{
				pOrderData->isFreshPrice = true;
				_marketDataMap[pOrderData->price] = pOrderData;
			}
			else if(_marketDataMap.contains(pOrderData->price))
			{
				auto oldOrderData = _marketDataMap[pOrderData->price];
				pOrderData->askMarketVolume = oldOrderData->askMarketVolume;
				pOrderData->bidMarketVolume = oldOrderData->bidMarketVolume;
				pOrderData->isFreshPrice = false;
			}
		}
	}

	endResetModel();
}