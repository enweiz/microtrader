#pragma once
#include "VolatilityCurve.h"

#include <QHash>

struct FittingParameters
{
	QHash<double, double> betas;
	double mean;
	double sd;
};
Q_DECLARE_METATYPE(FittingParameters)

class LocalLinearModelCurve :
	public VolatilityCurve
{
	friend class LocalLinearModelPlot;

public:
	LocalLinearModelCurve() = default;
	virtual ~LocalLinearModelCurve() = default;

	double getY(double x, CallPut callPut_ = CallPut::CALL) const override;
	QString getParameters() const override;
	void setParameters(QString paramStr_) override;

	int rowCount(const QModelIndex &parent = QModelIndex()) const override;
	int columnCount(const QModelIndex &parent = QModelIndex()) const override;
	QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
	QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;
	bool setData(const QModelIndex &index, const QVariant &value, int role = Qt::EditRole);
	Qt::ItemFlags flags(const QModelIndex &index) const override;

private:
	QMap<double, FittingParameters> _paramsByStrike;
	double _lambda;
	int _trainingDataSize;
	int _trainingLag;
	bool _isVegaWeighted;
};

