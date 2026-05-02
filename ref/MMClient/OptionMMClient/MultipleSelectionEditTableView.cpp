#include "MultipleSelectionEditTableView.h"
#include "MultipleSelectionEditDelegate.h"
#include <QKeyEvent>
MultipleSelectionEditTableView::MultipleSelectionEditTableView(QWidget *parent)
	:ResizableTableView(parent)
{
	MultipleSelectionEditDelegate* delegate = new MultipleSelectionEditDelegate(this);
	setItemDelegate(delegate);
}

void MultipleSelectionEditTableView::setModel(QAbstractItemModel *model)
{
	QTableView::setModel(model);
	connect(selectionModel(), &QItemSelectionModel::selectionChanged, this, &MultipleSelectionEditTableView::onSelectionChange);
}

void MultipleSelectionEditTableView::onSelectionChange(const QItemSelection &selected, const QItemSelection &deselected)
{
	//for (auto indx : selected.indexes())
	//{
	//	if (!_indexesWithOpenEdidor.contains(indx) && (model()->flags(indx) & Qt::ItemIsEditable))
	//		openPersistentEditor(indx);
	//}
	for (auto indx : deselected.indexes())
	{
		if (_indexesWithOpenEdidor.contains(indx))
			closePersistentEditor(indx);
	}
}

void MultipleSelectionEditTableView::onFocusedEditorClose()
{
	for (auto indx : selectedIndexes())
	{
		if (_indexesWithOpenEdidor.contains(indx))
		{
			closePersistentEditor(indx);
			_indexesWithOpenEdidor.remove(indx);
		}
	}
}

void MultipleSelectionEditTableView::keyPressEvent(QKeyEvent *event_)
{
	if (((event_->key() >= Qt::Key_0 && event_->key() <= Qt::Key_9) 
		|| event_->key() == Qt::Key_Period 
		|| event_->key() == Qt::Key_Minus 
		|| (event_->key() >= Qt::Key_A && event_->key() <= Qt::Key_Z))
		&& !(event_->modifiers() & Qt::ControlModifier))
	{
		QTableView::keyPressEvent(event_);
		for (auto indx : selectedIndexes())
		{
			if (!_indexesWithOpenEdidor.contains(indx) && (model()->flags(indx) & Qt::ItemIsEditable))
				openPersistentEditor(indx);
		}
	}
	else if (event_->key() == Qt::Key_Escape)
	{
		for (auto indx : selectedIndexes())
		{
			if (_indexesWithOpenEdidor.contains(indx))
			{
				closePersistentEditor(indx);
				_indexesWithOpenEdidor.remove(indx);
			}
		}
	}
	else
	{
		ResizableTableView::keyPressEvent(event_);
	}
}


void MultipleSelectionEditTableView::setItemDelegate(MultipleSelectionEditDelegate *delegate_)
{
	QTableView::setItemDelegate(delegate_);
	connect(delegate_, &MultipleSelectionEditDelegate::editorOpenedForIndex, this, &MultipleSelectionEditTableView::onOpenEditorForIndex);
	connect(delegate_, &MultipleSelectionEditDelegate::editorClosedForIndex, this, &MultipleSelectionEditTableView::onCloseEditorForIndex);
	connect(delegate_, &MultipleSelectionEditDelegate::focusedEditorClose, this, &MultipleSelectionEditTableView::onFocusedEditorClose);
}

void MultipleSelectionEditTableView::onOpenEditorForIndex(const QModelIndex& index)
{
	_indexesWithOpenEdidor.insert(index);
}

void MultipleSelectionEditTableView::onCloseEditorForIndex(const QModelIndex& index)
{
	_indexesWithOpenEdidor.remove(index);
}