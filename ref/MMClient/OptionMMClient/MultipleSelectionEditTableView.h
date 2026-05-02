#pragma once

#include "ResizableTableView.h"
#include <QSet>

#include "MultipleSelectionEditDelegate.h"

class MultipleSelectionEditTableView : public ResizableTableView
{
	Q_OBJECT

public:
	MultipleSelectionEditTableView(QWidget *parent);
	virtual ~MultipleSelectionEditTableView() = default;

	void setModel(QAbstractItemModel *model) override;

	void setItemDelegate(MultipleSelectionEditDelegate *);
	void keyPressEvent(QKeyEvent* event) override;


private slots:
	void onSelectionChange(const QItemSelection &selected, const QItemSelection &deselected);
	void onOpenEditorForIndex(const QModelIndex&);
	void onCloseEditorForIndex(const QModelIndex&);

public slots:
	void onFocusedEditorClose();

private:
	QSet<QModelIndex> _indexesWithOpenEdidor;
};
