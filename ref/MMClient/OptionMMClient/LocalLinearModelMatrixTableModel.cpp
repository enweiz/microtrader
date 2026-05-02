#include "LocalLinearModelMatrixTableModel.h"

LocalLinearModelMatrixTableModel::LocalLinearModelMatrixTableModel(QObject *parent)
	: QAbstractTableModel(parent)
{
}

LocalLinearModelMatrixTableModel::~LocalLinearModelMatrixTableModel()
{
}


int LocalLinearModelMatrixTableModel::rowCount(const QModelIndex &parent) const
{
	return _paramsByStrike.size();
}
int LocalLinearModelMatrixTableModel::columnCount(const QModelIndex &parent) const
{
	return _paramsByStrike.size();
}
QVariant LocalLinearModelMatrixTableModel::data(const QModelIndex &index, int role) const
{
	if (!index.isValid())
		return QVariant();
	switch (role)
	{
	case Qt::DisplayRole:
	{
		auto rowStrike = _strikes[index.row()];
		auto columnStrike = _strikes[index.column()];
		return _paramsByStrike[rowStrike].betas[columnStrike];
	}
	break;
	default:
		break;
	}
	return QVariant();
}
QVariant LocalLinearModelMatrixTableModel::headerData(int section, Qt::Orientation orientation, int role) const
{
	switch (role)
	{
	case Qt::DisplayRole:
		switch (orientation)
		{
		case Qt::Horizontal:
			return _strikes[section];
			break;
		case Qt::Vertical:
			return _strikes[section];
			break;
		default:
			break;
		}
		break;
	default:
		break;
	}
	return QVariant();
}
bool LocalLinearModelMatrixTableModel::setData(const QModelIndex &index, const QVariant &value, int role)
{
	return false;
}
Qt::ItemFlags LocalLinearModelMatrixTableModel::flags(const QModelIndex &index) const
{
	return QAbstractTableModel::flags(index);
}

void LocalLinearModelMatrixTableModel::setData(QMap<double, FittingParameters> const& matrix_)
{
	beginResetModel();
	_strikes.clear();
	_paramsByStrike = matrix_;
	for (auto strike : _paramsByStrike.keys())
	{
		_strikes.push_back(strike);
	}
	endResetModel();
}