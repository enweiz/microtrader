#pragma once

#include <QTableView>
#include <QWheelEvent>

class ResizableTableView : public QTableView
{
	Q_OBJECT

public:
	ResizableTableView(QWidget *parent);
	virtual ~ResizableTableView() = default;

	void keyPressEvent(QKeyEvent* event) override;
};
