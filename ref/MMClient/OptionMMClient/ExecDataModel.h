#pragma once

#include "DataTypes.h"

#include <QAbstractTableModel>
#include <QHash>
#include <cms/MapMessage.h>

enum class ExecColumnHeader
{
	INTERNAL_EXEC_ID,
	EXEC_ID,
	INSTRUMENT_ID,
	OPEN_CLOSE,
	EXEC_TYPE,
	VOLUME,
	STATUS,
	ERROR_MESSAGE,
	EXCHANGE_ID,
	PLATFORM_ID,
	UPDATE_TIME,

	//Count the total numer of columns
	Count
};

class ExecDataModel : public QAbstractTableModel
{
	Q_OBJECT

public:
	static ExecDataModel & getInstance()
	{
		static ExecDataModel instance;
		return instance;
	}

	virtual ~ExecDataModel() = default;

	int rowCount(const QModelIndex &parent = QModelIndex()) const override;
	int columnCount(const QModelIndex &parent = QModelIndex()) const override;
	QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
	QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;
	Qt::ItemFlags flags(const QModelIndex &index) const override;

	std::shared_ptr<ExecData> getDataById(int64_t execId_) { return _dataMap[execId_].second; }

	void sendExec(ExecData const& exec_);
	void deleteExec(ExecData const& exec_);

	void handleMessage(cms::MapMessage const* mapMessage_);

private:
	ExecDataModel(QObject *parent = Q_NULLPTR);
	ExecDataModel(ExecDataModel const& other_) = delete;
	ExecDataModel(ExecDataModel& other_) = delete;
	ExecDataModel& operator=(ExecDataModel const& rhs_) = delete;

	std::shared_ptr<ExecData> parseMessage(cms::MapMessage const*);

public slots:
	const QVector<std::shared_ptr<ExecData>>& data() { return _data; }
	void onDataUpdate(std::shared_ptr<ExecData> data_);

private:
	QVector<std::shared_ptr<ExecData>> _data;
	QHash<int64_t, QPair<int, std::shared_ptr<ExecData>>> _dataMap;
	QDateTime intTimeToDateTime(long long time_);

signals:
	void dataUpdated(std::shared_ptr<ExecData> orderData_);

public:
	static const QMap<ExecColumnHeader, QString> headerText;
};