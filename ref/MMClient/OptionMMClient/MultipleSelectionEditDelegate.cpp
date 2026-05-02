#include "MultipleSelectionEditDelegate.h"
#include <QTableView>
#include <QEvent>
#include <QKeyEvent>
#include <QApplication>
#include <QPainter>
#include <Windows.h>

MultipleSelectionEditDelegate::MultipleSelectionEditDelegate(QObject *parent) :
	QStyledItemDelegate(parent)
{
}

QWidget* MultipleSelectionEditDelegate::createEditor(QWidget *parent, const QStyleOptionViewItem &option, const QModelIndex &index) const
{
	if (index.data().canConvert<QString>())
	{
		auto edit = new QLineEdit(parent);
		connect(edit, &QLineEdit::returnPressed, this, &MultipleSelectionEditDelegate::onEditingFinish);
		if (_currentEdit != nullptr)
		{
			connect(_currentEdit, &QLineEdit::textEdited, edit, &QLineEdit::setText);
			_openedEditors.insert(index, edit);
			edit->setText(QString(static_cast<QChar>(_key)));
		}
		else
		{
			_currentEdit = edit;
			edit->setFocus(Qt::TabFocusReason);
		}
		emit editorOpenedForIndex(index);
		return edit;
	}
	else
	{
		return QStyledItemDelegate::createEditor(parent, option, index);
	}
}

void MultipleSelectionEditDelegate::onEditingFinish()
{
	if (sender() == _currentEdit)
	{
		commitData(_currentEdit);
		for (auto editor : _openedEditors)
		{
			emit editor->returnPressed();
		}
		closeEditor(_currentEdit);
	}
	else
	{
		auto editor = static_cast<QWidget*>(sender());
		commitData(editor);
		closeEditor(editor);
	}
}

void MultipleSelectionEditDelegate::destroyEditor(QWidget *editor, const QModelIndex &index) const
{

	QStyledItemDelegate::destroyEditor(editor, index);
	_openedEditors.remove(index);
	emit editorClosedForIndex(index);
	if (editor == _currentEdit)
	{
		_currentEdit = nullptr;
		emit focusedEditorClose();
	}
}

bool MultipleSelectionEditDelegate::editorEvent(QEvent *event, QAbstractItemModel *model, const QStyleOptionViewItem &option, const QModelIndex &index)
{
	if (event->type() == QEvent::KeyPress)
	{
		auto keyEvent = static_cast<QKeyEvent*>(event);
		if ((keyEvent->key() >= Qt::Key_0 && keyEvent->key() <= Qt::Key_9) 
			|| keyEvent->key() == Qt::Key_Period 
			|| keyEvent->key() == Qt::Key_Minus)
		{
			_key = keyEvent->key();
		}
		else if (keyEvent->key() >= Qt::Key_A && keyEvent->key() <= Qt::Key_Z)
		{
			bool capslockOn = GetKeyState(VK_CAPITAL) & 0b01;
			if ((keyEvent->modifiers() & Qt::ShiftModifier))
			{
				if (capslockOn)
					_key = keyEvent->key() + 32;
				else
					_key = keyEvent->key();
			}
			else
			{
				if (!capslockOn)
					_key = keyEvent->key() + 32;
				else
					_key = keyEvent->key();
			}
			return false;
		}
		//return QStyledItemDelegate::editorEvent(event, model, option, index);
	}
	return QStyledItemDelegate::editorEvent(event, model, option, index);
}

bool MultipleSelectionEditDelegate::eventFilter(QObject *object, QEvent *event)
{
	QWidget *editor = qobject_cast<QWidget*>(object);
	if (!editor)
		return false;
	if (event->type() == QEvent::KeyPress) 
	{
		switch (static_cast<QKeyEvent *>(event)->key())
		{
		case Qt::Key_Tab:
			emit closeEditor(editor, QAbstractItemDelegate::EditNextItem);
			return true;
		case Qt::Key_Backtab:
			emit closeEditor(editor, QAbstractItemDelegate::EditPreviousItem);
			return true;
		default:
			return QStyledItemDelegate::eventFilter(object, event);
		}
	}
	else if (event->type() == QEvent::FocusOut || (event->type() == QEvent::Hide && editor->isWindow())) {
		//the Hide event will take care of he editors that are in fact complete dialogs
		if (!editor->isActiveWindow() || (QApplication::focusWidget() != editor)) {
			QWidget *w = QApplication::focusWidget();
			while (w) { // don't worry about focus changes internally in the editor
				if (w == editor)
					return false;
				w = w->parentWidget();
			}
			emit closeEditor(editor, NoHint);
		}
	}
	else
	{
		return QStyledItemDelegate::eventFilter(object, event);
	}
	return false;
}

void MultipleSelectionEditDelegate::setEditorData(QWidget *editor, const QModelIndex &index) const
{

}