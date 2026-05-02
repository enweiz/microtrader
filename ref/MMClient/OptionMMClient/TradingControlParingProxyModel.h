#pragma once

#include <QAbstractProxyModel>

class TradingControlParingProxyModel : public QAbstractProxyModel
{
	Q_OBJECT

public:
	TradingControlParingProxyModel(QObject *parent);
	~TradingControlParingProxyModel();

	QModelIndex index(int row, int column, const QModelIndex & = QModelIndex()) const override;
	QModelIndex parent(const QModelIndex &index) const override;
	int rowCount(const QModelIndex &parent = QModelIndex()) const override;
	int columnCount(const QModelIndex &parent = QModelIndex()) const override;
	QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;
	void setSourceModel(QAbstractItemModel *sourceModel);
	QModelIndex mapToSource(const QModelIndex &proxyIndex) const override;
	QModelIndex mapFromSource(const QModelIndex &sourceIndex) const override;

	static int getCallPutParingColumn(int column_);
private:

	QHash<QModelIndex, QModelIndex> sourceToProxy;
	QHash<QModelIndex, QModelIndex> proxyToSource;
	QVector<int> _callRows;
};
