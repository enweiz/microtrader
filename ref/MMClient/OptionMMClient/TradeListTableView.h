#pragma once

#include "ResizableTableView.h"
#include <QSet>


class TradeListTableView : public ResizableTableView
{
	Q_OBJECT

public:
	TradeListTableView(QWidget *parent);
	virtual ~TradeListTableView() = default;

public slots:
	void onSaveColumn();
	void selectShowColumns();
};
