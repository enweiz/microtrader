#pragma once

#include "ContractViewProxyModel.h"
#include "InstrumentTableView.h"
#include "FramelessDialog.h"

class ContractWindow : public FramelessDialog
{
	Q_OBJECT
public:
	ContractWindow(QStringList instrumentIds_ = QStringList(), QWidget *parent = Q_NULLPTR);
	virtual ~ContractWindow() = default;

	QString getInstrumentsList();
	void setInstrumentsList(QString instrumentsStr);

private:
	ContractViewProxyModel *_contractProxyModel;
	InstrumentTableView *_instrumentTableView;
};