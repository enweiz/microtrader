#pragma once

#include "ResizableTableView.h"
#include <QSet>


class OrderListTableView : public ResizableTableView
{
	Q_OBJECT

public:
	OrderListTableView(QWidget *parent);
	virtual ~OrderListTableView() = default;

public slots:
	void onSaveColumn();
	void selectShowColumns();
protected:
	void keyPressEvent(QKeyEvent *event_) override;
};
