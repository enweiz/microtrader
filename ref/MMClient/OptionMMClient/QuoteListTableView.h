#pragma once  

#include "ResizableTableView.h"
#include <QSet>


class QuoteListTableView : public ResizableTableView
{
	Q_OBJECT

public:
	QuoteListTableView(QWidget *parent);
	virtual ~QuoteListTableView() = default;

public slots:
	void onSaveColumn();
	void selectShowColumns();
protected:
	void keyPressEvent(QKeyEvent *event_) override;
};
