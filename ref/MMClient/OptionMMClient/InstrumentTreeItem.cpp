#include "InstrumentTreeItem.h"

InstrumentTreeItem::InstrumentTreeItem(const InstrumentTreeItemData &data, InstrumentTreeItem *parent)
{
	_parentItem = parent;
	_itemData = data;
}

InstrumentTreeItem::~InstrumentTreeItem()
{
	qDeleteAll(_childItems);
}

void InstrumentTreeItem::appendChild(InstrumentTreeItem *item)
{
	_childItems.append(item);
}

InstrumentTreeItem *InstrumentTreeItem::child(int row)
{
	return _childItems.value(row);
}

int InstrumentTreeItem::childCount() const
{
	return _childItems.count();
}

void InstrumentTreeItem::childSort()
{
	auto lessThan = [](InstrumentTreeItem *left, InstrumentTreeItem *right) 
	{
		if (left->data().type != right->data().type)
			return left->data().type < right->data().type;
		return left->data().id < right->data().id; 
	};
	qSort(_childItems.begin(), _childItems.end(), lessThan);
}

int InstrumentTreeItem::row() const
{
	if (_parentItem)
		return _parentItem->_childItems.indexOf(const_cast<InstrumentTreeItem*>(this));

	return 0;
}


InstrumentTreeItemData InstrumentTreeItem::data() const
{
	return _itemData;
}

InstrumentTreeItem *InstrumentTreeItem::parentItem()
{
	return _parentItem;
}