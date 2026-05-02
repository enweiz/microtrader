#pragma once
#include "VolatilityCurve.h"

#include <map>
#include <QVector>
class MarketImpliedCurve : public VolatilityCurve
{
public:
	MarketImpliedCurve() = default;
	virtual ~MarketImpliedCurve() = default;

	double getY(double x, CallPut callPut_ = CallPut::CALL) const override;
	QString getParameters() const override;
	void setParameters(QString paramStr_) override;

	int rowCount(const QModelIndex &parent = QModelIndex()) const override;
	int columnCount(const QModelIndex &parent = QModelIndex()) const override;
	QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
	QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;
	Qt::ItemFlags flags(const QModelIndex &index) const override;

private:
	std::map<double, double> _impliedVolByStrike;
	QVector<double> _strikes;
	QVector<double> _impliedVols;
};

