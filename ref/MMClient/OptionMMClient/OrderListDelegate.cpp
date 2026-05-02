#include "OrderListDelegate.h"
#include "OrderDataModel.h"

OrderListDelegate::OrderListDelegate(QObject *parent)
	: QStyledItemDelegate(parent)
{
}

void OrderListDelegate::initStyleOption(QStyleOptionViewItem *option, const QModelIndex &index) const
{
	option->displayAlignment = Qt::AlignCenter;
	QStyledItemDelegate::initStyleOption(option, index);
	auto columnType = static_cast<OrderColumnHeader>(index.column());
	switch (columnType)
	{
	case OrderColumnHeader::LONG_SHORT:
		option->text = LongShortText[static_cast<LongShort>(index.data().toInt())];
		break;
	case OrderColumnHeader::OPEN_CLOSE:
		option->text = OpenCloseText[static_cast<OpenClose>(index.data().toInt())];
		break;
	case OrderColumnHeader::MATCH_CONDITION:
		option->text = MatchConditionText[static_cast<MatchCondition>(index.data().toInt())];
		break;
	case OrderColumnHeader::ORDER_TYPE:
		option->text = OrderTypeText[static_cast<OrderType>(index.data().toInt())];
		break;
	case OrderColumnHeader::EXCHANGE_ID:
		option->text = ExchangeIdText[static_cast<ExchangeId>(index.data().toInt())];
		break;
	case OrderColumnHeader::SOURCE_ID:
		option->text = SourceIdText[static_cast<SourceId>(index.data().toInt())];
		break;
	case OrderColumnHeader::STATUS:
		option->text = OrderStatusText[static_cast<OrderStatus>(index.data().toInt())];
		break;
	case OrderColumnHeader::PRICE:
		option->text = QString::number(index.data().toDouble(), 'f', 4);
		break;
	default:
		break;
	}
}