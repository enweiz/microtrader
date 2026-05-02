#pragma once

#include <QList>
#include <QString>
#include <QVariant>

enum class InstrumentTreeItemType
{
	ROOT,
	CURRENCY,
	EXCHANGE,
	UNDERLYING,
	EXPIRY,
	STRIKE,
	KIND,
	STOCK,
	FUTURE,
	OPTION
};
struct InstrumentTreeItemData
{
	InstrumentTreeItemType type;
	QVariant id;
	InstrumentData *data = nullptr;
};

class InstrumentTreeItem
{
public:
	explicit InstrumentTreeItem(const InstrumentTreeItemData &data, InstrumentTreeItem *parentItem = 0);
	~InstrumentTreeItem();

	void appendChild(InstrumentTreeItem *child);
	void deleteAllChilds();

	InstrumentTreeItem *child(int row);
	int childCount() const;
	void childSort();
	int columnCount() const;
	InstrumentTreeItemData data() const;
	int row() const;
	InstrumentTreeItem *parentItem();

private:
	QList<InstrumentTreeItem*> _childItems;
	InstrumentTreeItemData _itemData;
	InstrumentTreeItem *_parentItem;
};

