#pragma once

#include <QTreeView>
#include <QWheelEvent>

class ResizableTreeView : public QTreeView
{
	Q_OBJECT

public:
	ResizableTreeView(QWidget *parent);
	~ResizableTreeView();

	void wheelEvent(QWheelEvent *event) override;
};
