#include "ResizableTreeView.h"

ResizableTreeView::ResizableTreeView(QWidget *parent)
	: QTreeView(parent)
{
}

ResizableTreeView::~ResizableTreeView()
{
}

void ResizableTreeView::wheelEvent(QWheelEvent *event)
{
	if (event->modifiers() != Qt::KeyboardModifier::ControlModifier)
	{
		QTreeView::wheelEvent(event);
		return;
	}

	QFont font(this->font());

	if (event->delta() > 0)
	{
		font.setPointSize(font.pointSize() + 1);
	}
	else
	{
		font.setPointSize(font.pointSize() - 1);
	}
	
	this->setFont(font);
}
