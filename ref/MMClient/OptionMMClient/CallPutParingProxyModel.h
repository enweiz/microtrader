#pragma once

#include <QAbstractProxyModel>
#include <InstrumentDataModel.h>
#include <QVector>

class CallPutParingProxyModel : public QAbstractProxyModel
{
	Q_OBJECT

public:
	CallPutParingProxyModel(QObject *parent);
	~CallPutParingProxyModel();

	QModelIndex index(int row, int column, const QModelIndex & = QModelIndex()) const override;
	QModelIndex parent(const QModelIndex &index) const override;
	int rowCount(const QModelIndex &parent = QModelIndex()) const override;
	int columnCount(const QModelIndex &parent = QModelIndex()) const override;
	QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;
	void setInstrumentSourceModel(InstrumentDataModel *sourceModel);
	QModelIndex mapToSource(const QModelIndex &proxyIndex) const override;
	QModelIndex mapFromSource(const QModelIndex &sourceIndex) const override;

	static int getCallPutParingColumn(int column_);

public slots:
	void onSourceRowInsert(QModelIndex parent_, int start, int end);
	void onSourceModelReset();
private:
	int getRowNumber(std::shared_ptr<InstrumentData> pInstrument);

	QHash<QModelIndex, QModelIndex> sourceToProxy;
	QHash<QModelIndex, QModelIndex> proxyToSource;
	QVector<std::shared_ptr<InstrumentData>> _instrumentLookup;
	int _rows = 0;
};
