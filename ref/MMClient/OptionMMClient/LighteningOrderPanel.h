#pragma once

#include <QDialog>
#include <QTableView>
#include <QComboBox>
#include <QSpinBox>
#include <QCheckBox>

#include "InstrumentDataModel.h"
#include "LighteningOrderPanelDelegate.h"

class LighteningOrderPanel : public QDialog
{
	Q_OBJECT

public:
	static LighteningOrderPanel& getInstance()
	{
		static LighteningOrderPanel instance;
		return instance;
	}
	virtual ~LighteningOrderPanel() = default;

	void reset(std::shared_ptr<InstrumentData> pInstrument_);

	void sendOrder(int price_, LongShort longShort_);
	void deleteOrder(int price_, LongShort longShort_);

	int getTableHeight();

	void setOrderProfile(QString instrumentId_, QString portfolioId_, MatchCondition orderType_, int volume_, OpenClose openClose_);

	void setPortfolioAndInstrument(const QString& portfolioName, const QString& instrumentId);
public slots:
	void onInstrumentsReset();

private:
	LighteningOrderPanel(QWidget *parent = Q_NULLPTR);

	QTableView *_orderPanelTable = Q_NULLPTR;
	QComboBox *_instrumentComboBox = Q_NULLPTR;
	QComboBox *_portfolioComboBox = Q_NULLPTR;
	QComboBox *_openCloseComboBox = Q_NULLPTR;
	QComboBox *_orderTypeComboBox = Q_NULLPTR;
	QSpinBox *_volumeSpinBox = Q_NULLPTR;
	QCheckBox *_lockCheckBox = Q_NULLPTR;
	QCheckBox *_keepCenterCheckBox = Q_NULLPTR;
	QCheckBox *_autoDeleteOldOrderCheckBox = Q_NULLPTR;

	std::shared_ptr<InstrumentData> _pInstrument;
	LighteningOrderPanelDelegate* _orderPanelDelegate = Q_NULLPTR;

private slots:
	void onInstrumentComboBoxChanged(const QString &newContent_);
};