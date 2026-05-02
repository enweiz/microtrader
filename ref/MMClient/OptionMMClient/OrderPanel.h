#pragma once

#include <QWidget>
#include <memory>
#include "ui_OrderPanel.h"

#include "InstrumentDataModel.h"

class OrderPanel : public QWidget
{
	Q_OBJECT

public:
	static OrderPanel& getInstance()
	{
		static OrderPanel instance;
		return instance;
	}
	virtual ~OrderPanel() = default;

	void reset(std::shared_ptr<InstrumentData> pInstrument_, LongShort longShort_);
	void initialize(LongShort longShort_);

private:
	Ui::OrderPanel ui;
	std::shared_ptr<InstrumentData> _pInstrument;

	OrderPanel(QWidget *parent = Q_NULLPTR);

private slots:
	void onInstrumentsReset();

	void onOrderTypeChange(const QString &newContent_);
	void onBuyRationButtonCheck(bool checked_);
	void onSellRationButtonCheck(bool checked_);
	void onSendOrderButtonClick();
	void onInstrumentComboBoxChanged(const QString &newContent_);
	void onChangeModePushButtonClicked();

protected:
	bool eventFilter(QObject *obj, QEvent *event) override;
};
