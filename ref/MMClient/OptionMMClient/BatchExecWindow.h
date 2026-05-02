#pragma once

#include "InstrumentDataModel.h"

#include <QObject>
#include <QDialog>
#include <QTableView>
#include <QComboBox>
#include <QPushButton>
#include <QLineEdit>
#include <QButtonGroup>
#include <QRadioButton>
#include <QMap>

class BatchExecData : public QObject
{
	Q_OBJECT

public:
	BatchExecData(QObject *parent = Q_NULLPTR);
	virtual ~BatchExecData() = default;

	int id = -1;
	std::shared_ptr<InstrumentData> pIns = Q_NULLPTR;
	int volume = 0;
	QButtonGroup *execConditionRadioButtonGroup = Q_NULLPTR;

	enum class ExecCondition : unsigned char
	{
		EXEC,
		ABANDON,
		NO_ACTION,
	};
	ExecCondition execCondition = ExecCondition::NO_ACTION;

signals:
	void conditionChanged(int);

public slots:
	void onButtonClicked(int);
};

enum class BatchExecColumnHeader
{
	INSTRUMENT_ID,
	LONG_POS,
	VOLUME,
	EXEC,
	ABANDON,
	NO_EXEC,

	Count
};

class BatchExecModel : public QStandardItemModel
{
	Q_OBJECT

public:
	BatchExecModel(QObject *parent = Q_NULLPTR);
	virtual ~BatchExecModel() = default;

	QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
	bool setData(const QModelIndex &index, const QVariant &value, int role = Qt::EditRole) override;
	Qt::ItemFlags flags(const QModelIndex &index) const override;

	QVector<BatchExecData*> batchDatas;

public slots:
	void onConditionChanged(int);

private:
	static const QMap<BatchExecColumnHeader, QString> columnHeaderText;
};

class BatchExecWindow : public QDialog
{
	Q_OBJECT

public:
	BatchExecWindow(QWidget *parent = Q_NULLPTR);
	virtual ~BatchExecWindow() = default;

private:
	QTableView* _batchTable = Q_NULLPTR;
	QComboBox *_exchangeFilterComboBox = Q_NULLPTR;
	QComboBox *_underlyingFilterComboBox = Q_NULLPTR;
	QComboBox *_expiryDateFilterComboBox = Q_NULLPTR;
	QPushButton *_sendPushButton = Q_NULLPTR;

	void resetTable();

private slots:
	void onExchangeFilterCurrentChange(const QString &);
	void onUnderlyingFilterCurrentChange(const QString &);
	void onExpiryDateFilterCurrentChange(const QString &);
	void onSendPushButtonClicked(bool);
};