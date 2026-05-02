#pragma once

#include "InstrumentDataModel.h"
#include <QAbstractListModel>
#include <QStringList>

class InstrumentListModel : public QAbstractListModel
{
	Q_OBJECT

public:
	InstrumentListModel(QObject *parent);
	~InstrumentListModel();

	int rowCount(const QModelIndex &parent = QModelIndex()) const override;
	QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
	Qt::ItemFlags flags(const QModelIndex &index) const override;
	bool dropMimeData(const QMimeData *data, Qt::DropAction action, int row, int column, const QModelIndex &parent) override;
	QStringList mimeTypes() const override;
	Qt::DropActions supportedDropActions() const override;
	bool canDropMimeData(const QMimeData *data, Qt::DropAction action, int row, int column, const QModelIndex &parent) const override;

	QStringList getData() const { return _data; }
	void setData(QStringList instrumentIds_);


	ExchangeId exchangeId = ExchangeId::EXCHANGE_UNINITIALIZED;
	QString underlyingId;
	QDate expiryDate;
	double minTick;

public slots:
	void onClearInstruments();

private:
	QStringList _data;

	bool isInstrumentsConsistent(QStringList const& instrumentIds_) const;
};
