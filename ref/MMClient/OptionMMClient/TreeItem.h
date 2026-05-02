#pragma once
#include <QList>
#include <QAbstractItemModel>

template<typename TreeItemData>
class TreeItem
{
public:
	explicit TreeItem(const TreeItemData &data, TreeItem *parentItem = nullptr)
	{
		_parentItem = parentItem;
		_itemData = data;
	}

	~TreeItem()
	{
		qDeleteAll(_childItems);
	}

	void appendChild(TreeItem *child)
	{
		_childItems.append(child);
	}

	void deleteAllChilds()
	{
		for (auto child : _childItems)
		{
			delete child;
		}
		_childItems.clear();
	}

	TreeItem *child(int row)
	{
		return _childItems.value(row);
	}
	int childCount() const
	{
		return _childItems.count();
	}

	void childSort();

	int columnCount() const
	{
		return _childItems.count();
	}

	void setData(TreeItemData data)
	{
		_itemData = data;
	}
	TreeItemData data() const
	{
		return _itemData;
	}

	int row() const
	{
		if (_parentItem)
			return _parentItem->_childItems.indexOf(const_cast<TreeItem<TreeItemData>*>(this));

		return 0;
	}
	TreeItem *parentItem()
	{
		return _parentItem;
	}

	QList<TreeItem*> allLeafItems()
	{
		QList<TreeItem*> leafItems;
		std::function<void(TreeItem*)> getAllSubItems;
		getAllSubItems = [&getAllSubItems, &leafItems](TreeItem* parentItem)
		{
			if (parentItem->childCount() == 0)
			{
				leafItems << parentItem;
				return;
			}
			for(auto child : parentItem->_childItems)
			{
				getAllSubItems(child);
			}
		};
		getAllSubItems(this);
		return leafItems;
	}
	void updateData() {};
	void setStartIndex(const QModelIndex &index_)
	{
		if (!index_.isValid())
			return;
		if (!_startIndex.isValid())
		{
			_startIndex = index_;
		}
		else if (_startIndex.row() == index_.row() && _startIndex.parent() == index_.parent())
		{
			if (index_.column() < _startIndex.column())
				_startIndex = index_;
		}
	}

	void setEndIndex(const QModelIndex &index_)
	{
		if (!index_.isValid())
			return;
		if (!_endIndex.isValid())
		{
			_endIndex = index_;
		}
		else if (_endIndex.row() == index_.row() && _endIndex.parent() == index_.parent())
		{
			if (index_.column() < _endIndex.column())
				_endIndex = index_;
		}
	}

	void setModel(QAbstractItemModel *model_)
	{
		_model = model_;
	}

	QModelIndex startIndex() const { return _startIndex; }
	QModelIndex endIndex() const { return _endIndex; }
	QAbstractItemModel* model() const { return _model; }
	QList<TreeItem*> _childItems;

private:
	TreeItemData _itemData;
	TreeItem *_parentItem;
	QModelIndex _startIndex;
	QModelIndex _endIndex;
	QAbstractItemModel *_model = nullptr;
};
