#include "RiskTreeItem.h"



RiskTreeItem::RiskTreeItem(const RiskDataNew &data, TreeItem *parentItem = 0) :
	TreeItem<RiskDataNew>(data, parentItem)
{

}


RiskTreeItem::~RiskTreeItem()
{
}

void RiskTreeItem::updateData()
{
	_itemData.shortPosition = 0;

	if (_itemData.type != RiskDataNew::Type::PORTFOLIO && _itemData.type != RiskDataNew::Type::EXCHANGE)
	{
		double marketPositionPnl = 0;
		double marketTradingPnl = 0;
		double theoreticalPositionPnl = 0;
		double theoreticalTradingPnl = 0;
		for (int i = 0; i < childCount(); ++i)
		{
			marketPositionPnl += child(i)->data().marketPositionPnl;
			marketTradingPnl += child(i)->data().marketTradingPnl;
			theoreticalPositionPnl += child(i)->data().marketPositionPnl;
			theoreticalTradingPnl += child(i)->data().marketTradingPnl;
		}
		_itemData.marketPositionPnl = marketPositionPnl;
		_itemData.marketTradingPnl = marketTradingPnl;
		_itemData.theoreticalPositionPnl = theoreticalPositionPnl;
		_itemData.theoreticalTradingPnl = theoreticalTradingPnl;
	}
	else
	{
		double marketPositionPnl = 0;
		double marketTradingPnl = 0;
		double theoreticalPositionPnl = 0;
		double theoreticalTradingPnl = 0; 
		double skewCashDelta = 0;
		double skewCashGamma = 0;
		double vega = 0;
		double theta = 0;
		double slope = 0;
		for (int i = 0; i < childCount(); ++i)
		{
			marketPositionPnl += child(i)->data().marketPositionPnl;
			marketTradingPnl += child(i)->data().marketTradingPnl;
			theoreticalPositionPnl += child(i)->data().marketPositionPnl;
			theoreticalTradingPnl += child(i)->data().marketTradingPnl;
			skewCashDelta += child(i)->data().skewCashDelta;
			skewCashGamma += child(i)->data().skewCashGamma;
			vega += child(i)->data().vega;
			theta += child(i)->data().theta;
			slope += child(i)->data().slope;
		}
		_itemData.marketPositionPnl = marketPositionPnl;
		_itemData.marketTradingPnl = marketTradingPnl;
		_itemData.theoreticalPositionPnl = theoreticalPositionPnl;
		_itemData.theoreticalTradingPnl = theoreticalTradingPnl;
		_itemData.skewCashDelta = skewCashDelta;
		_itemData.skewCashGamma = skewCashGamma;
		_itemData.vega = vega;
		_itemData.theta = theta;
		_itemData.slope = slope;
	}
}
