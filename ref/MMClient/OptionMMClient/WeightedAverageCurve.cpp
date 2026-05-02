#include "WeightedAverageCurve.h"

#include <cassert>
double WeightedAverageCurve::getY(double x, CallPut callPut_) const
{
	if (_impliedVolByStrike.empty()) return 0;
	if (x <= _impliedVolByStrike.begin()->first)
	{
		return _impliedVolByStrike.begin()->second;
	}
	else if (x >= _impliedVolByStrike.rbegin()->first)
	{
		return _impliedVolByStrike.rbegin()->second;
	}
	else
	{
		auto upperBound = _impliedVolByStrike.upper_bound(x);
		auto lowerBound = --_impliedVolByStrike.upper_bound(x);
		auto x1 = lowerBound->first;
		auto y1 = lowerBound->second;
		auto x2 = upperBound->first;
		auto y2 = upperBound->second;
		return y1 + (y2 - y1) / (x2 - x1)*(x - x1);
	}
}

QString WeightedAverageCurve::getParameters() const
{
	return QString();
}
void WeightedAverageCurve::setParameters(QString paramStr_)
{
	beginResetModel();
	_strikes.clear();
	_impliedVols.clear();
	_impliedVolByStrike.clear();
	for (auto strikeVolString : paramStr_.split('|', QString::SkipEmptyParts))
	{
		auto parsedPair = strikeVolString.split('=');
		assert(parsedPair.size() == 2);
		auto strike = parsedPair[0].toDouble();
		auto vol = parsedPair[1].toDouble();
		_impliedVolByStrike[strike] = vol;
		_strikes.push_back(strike);
		_impliedVols.push_back(vol);
	}
	endResetModel();
}

int WeightedAverageCurve::rowCount(const QModelIndex &parent) const
{
	return _strikes.size();
}
int WeightedAverageCurve::columnCount(const QModelIndex &parent) const
{
	return 1;
}
QVariant WeightedAverageCurve::data(const QModelIndex &index, int role) const
{
	if (!index.isValid())
		return QVariant();
	switch (role)
	{
	case Qt::DisplayRole:
		return _impliedVols[index.row()];
		break;
	default:
		break;
	}
	return QVariant();
}
QVariant WeightedAverageCurve::headerData(int section, Qt::Orientation orientation, int role) const
{
	switch (role)
	{
	case Qt::DisplayRole:
		switch (orientation)
		{
		case Qt::Horizontal:
			switch (section)
			{
			case 0:
				return "Implied Vol";
			default:
				return QVariant();
			}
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

Qt::ItemFlags WeightedAverageCurve::flags(const QModelIndex &index) const
{
	return QAbstractTableModel::flags(index);
}
