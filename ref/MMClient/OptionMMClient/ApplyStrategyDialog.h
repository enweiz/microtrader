#pragma once

#include <QDialog>

#include "StrategyDataModel.h"

#include "ui_ApplyStrategyDialog.h"

class ApplyStrategyDialog : public QDialog
{
	Q_OBJECT

public:
	ApplyStrategyDialog(std::shared_ptr<StrategyData> pStrategy_, QWidget *parent = Q_NULLPTR);
	virtual ~ApplyStrategyDialog() = default;

	void setData(QStringList appliedInstruments_);
	QString getData() const;
	void accept() override;

private:
	Ui::ApplyStrategyDialog ui;
	std::shared_ptr<StrategyData> _pStrategy;
};
