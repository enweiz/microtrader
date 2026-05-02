#include <QStringList>
#include "ViewerTreeItem.h"

ViewerTreeItem::ViewerTreeItem(const QList<QVariant> &data, ViewerTreeItem *parent)
{
    m_parentItem = parent;
    m_itemData = data;
}

ViewerTreeItem::~ViewerTreeItem()
{
    qDeleteAll(m_childItems);
}

void ViewerTreeItem::deleteAllChilds()
{
	qDeleteAll(m_childItems);
}

void ViewerTreeItem::appendChild(ViewerTreeItem *item)
{
    m_childItems.append(item);
}

ViewerTreeItem *ViewerTreeItem::child(int row)
{
    return m_childItems.value(row);
}

int ViewerTreeItem::childCount() const
{
    return m_childItems.count();
}

int ViewerTreeItem::columnCount() const
{
    return m_itemData.count();
}

QVariant ViewerTreeItem::data(int column) const
{
    return m_itemData.value(column);
}

ViewerTreeItem *ViewerTreeItem::parentItem()
{
    return m_parentItem;
}

int ViewerTreeItem::row() const
{
    if (m_parentItem)
        return m_parentItem->m_childItems.indexOf(const_cast<ViewerTreeItem*>(this));

    return 0;
}
