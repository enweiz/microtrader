#pragma once

#include <QDialog>
#include <memory>
#include "DataTypes.h"
#include "ui_ConsolidateInstrumentForm.h"

class InstrumentListModel;
class ConsolidateInstrumentForm : public QDialog
{
	Q_OBJECT

public:
	ConsolidateInstrumentForm(QWidget *parent = Q_NULLPTR);
	ConsolidateInstrumentForm(std::shared_ptr<InstrumentData> pInstrument_, QWidget *parent = Q_NULLPTR);
	~ConsolidateInstrumentForm();

	void initialize();

private:
	Ui::ConsolidateInstrumentForm ui;
	InstrumentListModel* _model;
	std::shared_ptr<InstrumentData> _pInstrument;

private slots:
	void onDialogAccept();
};
