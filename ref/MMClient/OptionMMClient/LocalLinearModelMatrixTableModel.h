#pragma once

#include <QAbstractTableModel>

#include "LocalLinearModelCurve.h"

class LocalLinearModelMatrixTableModel : public QAbstractTableModel
{
	Q_OBJECT

public:
	LocalLinearModelMatrixTableModel(QObject *parent);
	~LocalLinearModelMatrixTableModel();

	int rowCount(const QModelIndex &parent = QModelIndex()) const override;
	int columnCount(const QModelIndex &parent = QModelIndex()) const override;
	QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
	QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;
	bool setData(const QModelIndex &index, const QVariant &value, int role = Qt::EditRole);
	Qt::ItemFlags flags(const QModelIndex &index) const override;

	void setData(QMap<double, FittingParameters> const& matrix_);
private:

	QMap<double, FittingParameters> _paramsByStrike;
	QVector<double> _strikes;
};
