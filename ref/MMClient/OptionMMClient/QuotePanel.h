#pragma once

#include <QWidget>
#include "ui_QuotePanel.h" 
#include <memory> 

#include "InstrumentDataModel.h"

class QuotePanel : public QWidget
{ 
	Q_OBJECT

public:
	static QuotePanel& getInstance()
	{
		static QuotePanel instance;
		return instance;
	}
	virtual ~QuotePanel() = default;

	void reset(std::shared_ptr<InstrumentData> pInstrument_);
	void initialize();

private:
	Ui::QuotePanel ui;
	std::shared_ptr<InstrumentData> _pInstrument;

	QuotePanel(QWidget *parent = Q_NULLPTR);

private slots:
	void onInstrumentsReset();
	 
	void onSendOrderButtonClick();
	void onInstrumentComboBoxChanged(const QString &newContent_); 

protected:
	bool eventFilter(QObject *obj, QEvent *event) override;
};
