#pragma once

#include <QList>
#include <QVariant>

class ViewerTreeItem
{
public:
    explicit ViewerTreeItem(const QList<QVariant> &data, ViewerTreeItem *parentItem = 0);
    ~ViewerTreeItem();

    void appendChild(ViewerTreeItem *child);
	void deleteAllChilds();

	ViewerTreeItem *child(int row);
    int childCount() const;
    int columnCount() const;
    QVariant data(int column) const;
    int row() const;
	ViewerTreeItem *parentItem();

private:
    QList<ViewerTreeItem*> m_childItems;
    QList<QVariant> m_itemData;
	ViewerTreeItem *m_parentItem;
};
