#pragma once

#include <QSortFilterProxyModel>
#include <QSet>
#include <QString>

class ContractViewProxyModel : public QSortFilterProxyModel
{
	Q_OBJECT

public:
	ContractViewProxyModel(QStringList instrumentIds_ = QStringList(), QObject *parent = Q_NULLPTR);
	virtual ~ContractViewProxyModel() = default;

	bool filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const override;
	bool filterAcceptsColumn(int sourceRow, const QModelIndex &sourceParent) const override;

	Qt::ItemFlags flags(const QModelIndex &index) const override;
	bool dropMimeData(const QMimeData *data, Qt::DropAction action, int row, int column, const QModelIndex &parent) override;
	QStringList mimeTypes() const override;
	Qt::DropActions supportedDropActions() const override;
	bool canDropMimeData(const QMimeData *data, Qt::DropAction action, int row, int column, const QModelIndex &parent) const override;

	QSet<QString> getInstrumentsList();

private:
	QSet<QString> _instrumentsToShow;
};
