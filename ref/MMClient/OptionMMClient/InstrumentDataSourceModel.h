#pragma once

#include <QAbstractItemModel>
#include <QList>
#include <QString>
#include <QMap>

#include "InstrumentDataModel.h"
#include "TreeItem.h"

enum class InstrumentTreeItemType
{
	ROOT,
	CURRENCY,
	EXCHANGE,
	UNDERLYING,
	EXPIRY,
	STRIKE,
	KIND,
	STOCK,
	FUTURE,
	OPTION
};
struct InstrumentTreeItemData
{
	InstrumentTreeItemType type;
	QVariant id;
	std::shared_ptr<InstrumentData> data;
};

void TreeItem<InstrumentTreeItemData>::childSort();

class InstrumentDataSourceModel : public QAbstractItemModel
{
	Q_OBJECT

public:
	static InstrumentDataSourceModel& getInstance()
	{
		static InstrumentDataSourceModel instance;
		return instance;
	}

	InstrumentDataSourceModel(QObject *parent = Q_NULLPTR);
	~InstrumentDataSourceModel();

	QVariant data(const QModelIndex &index, int role) const override;
	Qt::ItemFlags flags(const QModelIndex &index) const override;
	QVariant headerData(int section, Qt::Orientation orientation,
		int role = Qt::DisplayRole) const override;
	QModelIndex index(int row, int column,
		const QModelIndex &parent = QModelIndex()) const override;
	QModelIndex parent(const QModelIndex &index) const override;
	int rowCount(const QModelIndex &parent = QModelIndex()) const override;
	int columnCount(const QModelIndex &parent = QModelIndex()) const override;
	bool hasChildren(const QModelIndex &parent = QModelIndex()) const override;
	QMimeData *mimeData(const QModelIndexList &indexes) const override;
	QStringList mimeTypes() const; 

	bool initializeData();
	QMap<QString, QMap<QString, QVector<QString>>> data() const
	{
		return _data;
	}


private:
	void setupModelData(TreeItem<InstrumentTreeItemData> *parent);
	QMap<QString, QMap<QString, QVector<QString>>> _data;

	TreeItem<InstrumentTreeItemData> *_rootItem;
	bool _isDataInitialized = false;

public slots:
	void onSouceModelReset();
	void onDataGet(PlatformId platformId_, ExchangeId exchangeId_, QVector<QString> const& underlyings_);
};
