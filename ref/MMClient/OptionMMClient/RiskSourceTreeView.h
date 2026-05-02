#pragma once

#include "ResizableTreeView.h"
#include <QSet>


class RiskSourceTreeView : public ResizableTreeView
{
	Q_OBJECT

public:
	RiskSourceTreeView(QWidget *parent);
	virtual ~RiskSourceTreeView() = default;

	void mouseDoubleClickEvent(QMouseEvent *event);
public slots:
	void onSaveColumn();
	void selectShowColumns();
	void onResetPnL();

private slots:
	void onCustomTableContextMenuRequest(QPoint pos_);
	void onContentCustomTableContextMenuRequest(QPoint pos_);
};
