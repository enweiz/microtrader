#pragma once

#include <QAbstractTableModel>
#include <QAbstractItemModel>
#include <QTime>

struct ViewerEditData
{
	QString key;
	QString value;
};

class ViewerEditModel : public QAbstractTableModel
{
	Q_OBJECT

signals:
	void requestMessage(std::string msg);

public:
	ViewerEditModel(QString instrumentid, QObject *parent);
	~ViewerEditModel();

	int rowCount(const QModelIndex &parent = QModelIndex()) const override;
	int columnCount(const QModelIndex &parent = QModelIndex()) const override;
	QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
	QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;
	void setData(QString instrumentid);
	bool setData(const QModelIndex &index, const QVariant &value, int role = Qt::EditRole);
	Qt::ItemFlags flags(const QModelIndex &index) const override;

private:
	QVector<QString> _headers
	{
		"Key",
		"Value"
	};

	QVector<ViewerEditData> _data;
};
