#include "LighteningOrderPanelDelegate.h"
#include "LighteningOrderPanel.h"
#include <QMouseEvent>

bool LighteningOrderPanelDelegate::editorEvent(QEvent *event, QAbstractItemModel *model, const QStyleOptionViewItem &option, const QModelIndex &index)
{
	switch (event->type())
	{
	case QEvent::MouseButtonPress:
	{
		auto& pOrderData = index.data(Qt::UserRole).value<std::shared_ptr<LighteningOrderData>>();
		if (pOrderData->isValidPrice && !_lockFlag)
		{
			switch (static_cast<LighteningOrderPanelColumnHeader>(index.column()))
			{
			case LighteningOrderPanelColumnHeader::BID_MARKET_VOLUME:
				LighteningOrderPanel::getInstance().sendOrder(pOrderData->price, LongShort::LONG);
				break;
			case LighteningOrderPanelColumnHeader::BID_EXCHANGE_ORDER_VOLUME:
				LighteningOrderPanel::getInstance().deleteOrder(pOrderData->price, LongShort::LONG);
				break;
			case LighteningOrderPanelColumnHeader::ASK_MARKET_VOLUME:
				LighteningOrderPanel::getInstance().sendOrder(pOrderData->price, LongShort::SHORT);
				break;
			case LighteningOrderPanelColumnHeader::ASK_EXCHANGE_ORDER_VOLUME:
				LighteningOrderPanel::getInstance().deleteOrder(pOrderData->price, LongShort::SHORT);
				break;
			default:
				break;
			}
		}
	}
	break;
	default:
		break;
	}

	return true;
}
