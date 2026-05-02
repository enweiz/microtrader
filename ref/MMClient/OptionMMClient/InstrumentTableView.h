#pragma once
#include "MultipleSelectionEditTableView.h"

enum class TableColumnStyle
{
	SINGLE_COLUMN,
	DOUBLE_COLUMNS,

	UNINITIAL_COLUMN,
};

class InstrumentTableView :
	public MultipleSelectionEditTableView
{
	Q_OBJECT
public:
	InstrumentTableView(QString name_, QWidget *parent = Q_NULLPTR);
	virtual ~InstrumentTableView() = default;

	void keyPressEvent(QKeyEvent* event) override;
	TableColumnStyle tableStyle = TableColumnStyle::UNINITIAL_COLUMN;

private slots:
	void onCustomTableContextMenuRequest(QPoint pos_);
	void onDoubleClick(QModelIndex const& index_);

public slots:
	virtual void onSaveColumn();
protected:
	QString _name;
};